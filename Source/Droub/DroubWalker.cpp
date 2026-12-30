#include "DroubWalker.h"
#include "DroubMaterials.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

UStaticMeshComponent* ADroubWalker::Part(const TCHAR* Name, USceneComponent* To, UStaticMesh* Mesh, const FVector& AtCm, const FVector& Size)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetStaticMesh(Mesh);
	C->SetupAttachment(To);
	C->SetRelativeLocation(AtCm);
	C->SetRelativeScale3D(Size);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return C;
}

ADroubWalker::ADroubWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	GetCapsuleComponent()->InitCapsuleSize(30.f, 88.f);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = false;
	M->MaxStepHeight = 45.f;
	M->JumpZVelocity = 420.f;
	M->MaxAcceleration = 1400.f;
	M->BrakingDecelerationWalking = 1600.f;
	M->GetNavAgentPropertiesRef().bCanCrouch = true;
	M->SetCrouchedHalfHeight(58.f);

	Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
	Figure->SetupAttachment(GetCapsuleComponent());
	Figure->SetRelativeLocation(FVector(0, 0, -88));
	Torso = Part(TEXT("Torso"), Figure, Cube.Object, FVector(0, 0, 115), FVector(0.23, 0.40, 0.58));
	Head = Part(TEXT("Head"), Figure, Sphere.Object, FVector(2, 0, 161), FVector(0.20, 0.18, 0.25));
	Hair = Part(TEXT("Hair"), Figure, Sphere.Object, FVector(-1, 0, 167), FVector(0.21, 0.19, 0.18));
	Bag = Part(TEXT("Bag"), Figure, Cube.Object, FVector(36, 0, 108), FVector(0.26, 0.36, 0.22));
	Bag->SetVisibility(false);
	const TCHAR* Names[] = {TEXT("ArmL"), TEXT("ArmR"), TEXT("LegL"), TEXT("LegR")};
	const TCHAR* Bones[] = {TEXT("ArmLPart"), TEXT("ArmRPart"), TEXT("LegLPart"), TEXT("LegRPart")};
	const TCHAR* Ends[] = {TEXT("HandL"), TEXT("HandR"), TEXT("ShoeL"), TEXT("ShoeR")};
	for (int32 i = 0; i < 4; ++i)
	{
		const double Side = i % 2 ? 1 : -1;
		USceneComponent* J = CreateDefaultSubobject<USceneComponent>(Names[i]);
		J->SetupAttachment(Figure);
		J->SetRelativeLocation(i < 2 ? FVector(0, Side * 26, 140) : FVector(0, Side * 10, 88));
		Joints.Add(J);
		Limbs.Add(Part(Bones[i], J, Cube.Object, FVector(0, 0, i < 2 ? -28 : -40), i < 2 ? FVector(0.11, 0.10, 0.54) : FVector(0.16, 0.15, 0.80)));
		Limbs.Add(Part(Ends[i], J, Cube.Object, i < 2 ? FVector(0, 0, -60) : FVector(5, 0, -83), i < 2 ? FVector(0.09, 0.08, 0.11) : FVector(0.27, 0.11, 0.09)));
	}
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
}

void ADroubWalker::Paint(UStaticMeshComponent* C, const FLinearColor& Color)
{
	C->SetMaterial(0, DroubMat::Make(this, TEXT("Plaster"), Color));
}

void ADroubWalker::FaceTo(double YawDegrees)
{
	Yaw = YawDegrees;
	SetActorRotation(FRotator(0, YawDegrees, 0));
	const FLinearColor Skin(0.42f, 0.25f, 0.16f), Shirt(0.05f, 0.20f, 0.13f), Trousers(0.03f, 0.04f, 0.08f);
	Paint(Torso, Shirt);
	Paint(Head, Skin);
	Paint(Hair, FLinearColor(0.012f, 0.009f, 0.007f));
	Paint(Bag, FLinearColor(0.62f, 0.45f, 0.26f));
	for (int32 i = 0; i < Limbs.Num(); ++i) { Paint(Limbs[i], i == 1 || i == 3 ? Skin : i < 4 ? Shirt : i % 2 ? FLinearColor(0.6f, 0.6f, 0.6f) : Trousers); }
}

void ADroubWalker::Look(float YawDelta, float PitchDelta)
{
	Yaw = FMath::Fmod(Yaw + YawDelta, 360.0);
	Pitch = FMath::Clamp(Pitch + PitchDelta, -75.0, 70.0);
}

FVector ADroubWalker::ViewDirection() const { return FRotator(Pitch, Yaw, 0).Vector(); }
FVector ADroubWalker::Feet() const { return (GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) / 100.0; }
FVector ADroubWalker::Eyes() const { return GetActorLocation() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 14.0); }

void ADroubWalker::Walk(const FVector2D& Move, bool bSprint, bool bSlow, float Dt)
{
	GetCharacterMovement()->MaxWalkSpeed = bSprint ? 560.f : bSlow ? 150.f : 300.f;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 130.f;
	const FVector Fwd = FRotator(0, Yaw, 0).Vector(), Right(-Fwd.Y, Fwd.X, 0);
	const FVector Dir = Fwd * Move.X + Right * Move.Y;
	if (Dir.Size2D() > 0.05) { AddMovementInput(Dir, 1.f); }
	// First person turns with the eyes; third person turns towards the way it walks.
	const double Want = bFirst || Dir.Size2D() <= 0.05 ? (bFirst ? Yaw : GetActorRotation().Yaw) : FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, Want, 0), Dt, bFirst ? 30.f : 11.f));
}

void ADroubWalker::SetFirstPerson(bool bOn)
{
	bFirst = bOn;
	// Only the head hides from the owner; its shadow and the rest of the body stay.
	for (UStaticMeshComponent* C : {Head.Get(), Hair.Get()}) { C->SetOwnerNoSee(bOn); C->bCastHiddenShadow = true; }
}

void ADroubWalker::SetCarrying(bool bOn)
{
	bCarry = bOn;
	Bag->SetVisibility(bOn);
}

void ADroubWalker::UpdateFigure(float Dt)
{
	const double Speed = GetVelocity().Size2D() / 100.0;
	const bool bGround = GetCharacterMovement()->IsMovingOnGround();
	// The step length follows the real speed, so the feet do not slide.
	const double StepLength = 0.55 + 0.18 * Speed;
	if (bGround) { Stride = FMath::Fmod(Stride + Speed * Dt / StepLength * UE_PI, UE_TWO_PI); }
	const double Swing = bGround ? FMath::Clamp(Speed * 0.22, 0.0, 0.85) * FMath::Sin(Stride) : 0.5;
	for (int32 i = 0; i < 4; ++i)
	{
		const double Phase = (i == 0 || i == 3) ? 1 : -1;
		const double Angle = i < 2 ? (bCarry ? -1.15 : Phase * Swing * 0.8) : Phase * -Swing;
		Joints[i]->SetRelativeRotation(FQuat(FVector::RightVector, Angle));
	}
	Figure->SetRelativeLocation(FVector(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 1.5 * FMath::Abs(FMath::Sin(Stride)) * FMath::Min(1.0, Speed)));

	const FRotator View(Pitch, Yaw, 0);
	const FVector Eye = Eyes();
	if (bFirst)
	{
		Camera->SetWorldLocationAndRotation(Eye + FRotator(0, Yaw, 0).Vector() * 9, View);
	}
	else
	{
		const FVector Pivot = Eye + FVector(0, 0, 8) + FRotator(0, Yaw + 90, 0).Vector() * 28;
		const FVector Back = View.Vector() * -1.0;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(DroubWalkCamera), false, this);
		// A small ball instead of a line keeps the view out of walls, shelves and roofs.
		const bool bWall = GetWorld()->SweepSingleByChannel(Hit, Eye, Pivot + Back * CameraDistance, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Q);
		const float Free = bWall ? FMath::Max(25.f, CameraDistance * Hit.Time) : CameraDistance;
		Reach = Free < Reach ? Free : FMath::FInterpTo(Reach, Free, Dt, 4.f);  // in at once, out gently
		const double Share = Reach / CameraDistance;
		Camera->SetWorldLocationAndRotation(FMath::Lerp(Eye, Pivot, Share) + Back * Reach, View);
		Figure->SetVisibility(Reach > 55.f, true);
		if (Reach > 55.f) { Bag->SetVisibility(bCarry); }
	}
	Camera->SetFieldOfView(bFirst ? 88.f : 78.f);
}

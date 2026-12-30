#include "DroubCar.h"
#include "DroubEngineAudio.h"
#include "DroubMaterials.h"
#include "DroubMesh.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

using namespace droub;

ADroubCar::ADroubCar()
{
	PrimaryActorTick.bCanEverTick = false;  // the game mode steps every car in a fixed order
	AutoPossessAI = EAutoPossessAI::Disabled;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	SphereMesh = Sphere.Object;
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionObjectType(ECC_Vehicle);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);  // people walk around a parked car
	SetRootComponent(Box);

	Shell = CreateDefaultSubobject<USceneComponent>(TEXT("Shell"));
	Shell->SetupAttachment(Box);
	Body = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Shell);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Box);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);

	Audio = CreateDefaultSubobject<UDroubEngineAudio>(TEXT("Audio"));
	Audio->SetupAttachment(Box);
}

UStaticMeshComponent* ADroubCar::AddBox(const FVector& Center, const FVector& Size, UMaterialInstanceDynamic* Mat)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(CubeMesh);
	C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(Shell);
	C->SetRelativeLocation(Center * 100.0);
	C->SetRelativeScale3D(Size);
	C->RegisterComponent();
	return C;
}

namespace
{
	// Side silhouettes, all original. Fractions of body length from the rear (0) to the nose (1); heights in metres.
	struct FShape { double Length, Belt, Nose, Tail, Roof, RearBase, RearRoof, FrontRoof, FrontBase, Clearance; bool bOpen; };
	FShape ShapeFor(const VehicleSpec& S)
	{
		const FString B = UTF8_TO_TCHAR(S.body);
		const double W = S.wheelbase;
		const double C = S.wheelRadius * 0.62;
		if (B == TEXT("hatch4"))    return {W + 1.25, 0.90, 0.80, 0.98, 1.55, 0.01, 0.06, 0.55, 0.70, C, false};
		if (B == TEXT("classic4"))  return {W + 1.75, 0.92, 0.80, 0.82, 1.46, 0.17, 0.29, 0.53, 0.69, C, false};
		if (B == TEXT("raised"))    return {W + 1.48, 1.00, 0.82, 1.03, 1.57, 0.01, 0.09, 0.53, 0.72, C + 0.07, false};
		if (B == TEXT("hatch"))     return {W + 1.45, 0.92, 0.72, 0.95, 1.45, 0.01, 0.10, 0.52, 0.72, C, false};
		if (B == TEXT("micro"))     return {W + 1.05, 0.92, 0.78, 0.95, 1.46, 0.02, 0.08, 0.60, 0.82, C, false};
		if (B == TEXT("coupe"))     return {W + 1.60, 0.88, 0.68, 0.90, 1.32, 0.10, 0.26, 0.48, 0.68, C, false};
		if (B == TEXT("classic"))   return {W + 1.55, 0.86, 0.76, 0.82, 1.32, 0.10, 0.27, 0.48, 0.64, C, false};
		if (B == TEXT("muscle"))    return {W + 1.95, 0.92, 0.84, 0.90, 1.34, 0.12, 0.26, 0.44, 0.60, C, false};
		if (B == TEXT("sedan"))     return {W + 1.80, 0.93, 0.76, 0.93, 1.44, 0.16, 0.27, 0.52, 0.70, C, false};
		if (B == TEXT("wagon"))     return {W + 1.90, 0.94, 0.77, 0.95, 1.47, 0.01, 0.07, 0.53, 0.70, C, false};
		if (B == TEXT("van"))       return {W + 1.50, 1.10, 0.92, 1.12, 1.95, 0.00, 0.02, 0.70, 0.86, C, false};
		if (B == TEXT("minitruck")) return {W + 1.30, 0.98, 0.98, 0.85, 1.80, 0.66, 0.67, 0.92, 0.99, C, false};
		if (B == TEXT("pickup"))    return {W + 2.10, 1.08, 1.02, 1.08, 1.78, 0.42, 0.45, 0.60, 0.72, C + 0.1, false};
		if (B == TEXT("suv"))       return {W + 1.50, 1.12, 1.04, 1.12, 1.85, 0.01, 0.04, 0.58, 0.70, C + 0.1, false};
		if (B == TEXT("buggy"))     return {W + 0.80, 0.82, 0.60, 0.80, 1.55, 0.18, 0.32, 0.52, 0.66, C + 0.1, true};
		if (B == TEXT("roadster"))  return {W + 1.45, 0.84, 0.66, 0.84, 1.16, 0.36, 0.38, 0.52, 0.62, C, true};
		if (B == TEXT("wedge"))     return {W + 1.70, 0.82, 0.52, 0.88, 1.14, 0.18, 0.34, 0.50, 0.72, C, false};
		if (B == TEXT("super"))     return {W + 1.80, 0.80, 0.52, 0.86, 1.14, 0.18, 0.40, 0.55, 0.76, C, false};
		if (B == TEXT("gt"))        return {W + 1.95, 0.88, 0.68, 0.86, 1.28, 0.08, 0.28, 0.46, 0.62, C, false};
		if (B == TEXT("openwheel")) return {W + 1.60, 0.60, 0.34, 0.55, 0.95, 0.34, 0.36, 0.44, 0.50, 0.07, true};
		return {W + 1.80, 0.70, 0.46, 0.72, 1.05, 0.22, 0.42, 0.58, 0.74, 0.08, false};  // prototype
	}
}

void ADroubCar::BuildBody(const VehicleSpec& S, const FLinearColor& Paint)
{
	const FShape F = ShapeFor(S);
	const double L = F.Length, Base = -S.cgHeight - S.wheelRadius;  // ground level in actor space
	const double AxleMid = S.wheelbase * (0.5 - S.frontShare);
	const double HalfW = S.track / 2 + 0.10;
	BodyLength = L;
	RoofZ = Base + F.Roof;
	const auto X = [&](double T) { return AxleMid + (T - 0.5) * L; };

	// Lower body: rounded nose and tail, tucked sills.
	struct FStation { double T, Top, Width; };
	const TArray<FStation> St = {
		{0.0, F.Tail - 0.10, 0.90}, {0.03, F.Tail, 0.97}, {0.25, FMath::Max(F.Belt, F.Tail - 0.02), 1.0}, {0.60, F.Belt, 1.0},
		{F.FrontBase, F.Belt - 0.01, 0.99}, {0.94, F.Nose, 0.94}, {1.0, F.Nose - 0.12, 0.84}};
	FFlatMesh Hull;
	for (int32 i = 0; i + 1 < St.Num(); ++i)
	{
		const auto Ring = [&](const FStation& Q)
		{
			const double W = HalfW * Q.Width, Mid = F.Clearance + (Q.Top - F.Clearance) * 0.55;
			return TArray<FVector>{
				FVector(X(Q.T), W * 0.90, Base + F.Clearance), FVector(X(Q.T), W, Base + Mid), FVector(X(Q.T), W * 0.90, Base + Q.Top),
				FVector(X(Q.T), -W * 0.90, Base + Q.Top), FVector(X(Q.T), -W, Base + Mid), FVector(X(Q.T), -W * 0.90, Base + F.Clearance)};
		};
		const TArray<FVector> A = Ring(St[i]), B = Ring(St[i + 1]);
		const FVector Out[6] = {FVector(0, 1, 0), FVector(0, 1, 0.3), FVector(0, 0, 1), FVector(0, -1, 0.3), FVector(0, -1, 0), FVector(0, 0, -1)};
		for (int32 k = 0; k < 6; ++k) { Hull.Quad(A[k], B[k], B[(k + 1) % 6], A[(k + 1) % 6], Out[k]); }
		if (i == 0) { Hull.Quad(A[0], A[1], A[4], A[5], FVector(-1, 0, 0)); Hull.Quad(A[1], A[2], A[3], A[4], FVector(-1, 0, 0)); }
		if (i + 2 == St.Num()) { Hull.Quad(B[0], B[1], B[4], B[5], FVector(1, 0, 0)); Hull.Quad(B[1], B[2], B[3], B[4], FVector(1, 0, 0)); }
	}

	// Cabin: glass sides with a painted roof. Open cars keep only a windscreen.
	FFlatMesh Glass;
	const double BeltW = HalfW * 0.88, RoofW = HalfW * 0.70, Belt = Base + F.Belt, Roof = Base + F.Roof;
	const FVector RB(X(F.RearBase), BeltW, Belt), RR(X(F.RearRoof), RoofW, Roof), FR(X(F.FrontRoof), RoofW, Roof), FB(X(F.FrontBase), BeltW, Belt);
	const auto M = [](const FVector& P) { return FVector(P.X, -P.Y, P.Z); };
	Glass.Quad(FR, FB, M(FB), M(FR), FVector(1, 0, 1));
	if (!F.bOpen)
	{
		Glass.Quad(RB, RR, M(RR), M(RB), FVector(-1, 0, 1));
		Glass.Quad(RB, FB, FR, RR, FVector(0, 1, 0));
		Glass.Quad(M(RB), M(FB), M(FR), M(RR), FVector(0, -1, 0));
		const FVector Up(0, 0, 0.025);
		Hull.Quad(RR + Up, FR + Up, M(FR) + Up, M(RR) + Up, FVector(0, 0, 1));
	}
	Hull.Commit(Body, 0, DroubMat::Make(this, TEXT("CarPaint"), Paint));
	Glass.Commit(Body, 1, DroubMat::Make(this, TEXT("Glass"), FLinearColor(0.01f, 0.013f, 0.018f)));

	UMaterialInstanceDynamic* Dark = DroubMat::Make(this, TEXT("Rubber"), FLinearColor(0.012f, 0.012f, 0.014f));
	UMaterialInstanceDynamic* Metal = DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.55f, 0.55f, 0.58f));
	UMaterialInstanceDynamic* Plate = DroubMat::Make(this, TEXT("Plastic"), FLinearColor(0.8f, 0.8f, 0.78f));
	BrakeMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.35f, 0.005f, 0.005f));
	LampMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.8f, 0.8f, 0.75f));
	ReverseMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.5f, 0.5f, 0.5f));

	const double Rear = X(0) - 0.01, Front = X(1);
	for (int32 i = 0; i < 2; ++i) { SignalMat[i] = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.45f, 0.16f, 0.01f)); }
	AddBox(FVector(Rear + 0.02, 0, Base + F.Clearance + 0.12), FVector(0.10, HalfW * 1.7, 0.22), Dark);     // rear diffuser
	AddBox(FVector(Front - 0.03, 0, Base + F.Clearance + 0.10), FVector(0.10, HalfW * 1.6, 0.18), Dark);     // front lip
	AddBox(FVector(Rear - 0.005, 0, Base + F.Tail * 0.66), FVector(0.03, 0.46, 0.11), Plate);
	for (const int32 Side : {-1, 1})
	{
		AddBox(FVector(Rear + 0.01, Side * HalfW * 0.68, Base + F.Tail - 0.22), FVector(0.05, HalfW * 0.42, 0.11), BrakeMat);
		AddBox(FVector(Rear, Side * HalfW * 0.36, Base + F.Tail - 0.22), FVector(0.05, HalfW * 0.14, 0.09), ReverseMat);
		AddBox(FVector(Front - 0.05, Side * HalfW * 0.62, Base + F.Nose - 0.20), FVector(0.08, HalfW * 0.36, 0.10), LampMat);
		UMaterialInstanceDynamic* Amber = SignalMat[Side > 0 ? 1 : 0];
		AddBox(FVector(Rear + 0.01, Side * HalfW * 0.90, Base + F.Tail - 0.22), FVector(0.06, HalfW * 0.10, 0.11), Amber);
		AddBox(FVector(Front - 0.07, Side * HalfW * 0.82, Base + F.Nose - 0.20), FVector(0.08, HalfW * 0.09, 0.09), Amber);
		AddBox(FVector(X(F.FrontBase) + 0.10, Side * (HalfW + 0.005), Belt - 0.16), FVector(0.09, 0.02, 0.04), Amber);  // side repeater
		AddBox(FVector(X(F.FrontBase) - 0.18, Side * (HalfW + 0.09), Belt + 0.05), FVector(0.12, 0.17, 0.11), Dark);  // mirrors
		for (const double Pipe : {0.50, 0.62})
		{
			AddBox(FVector(Rear - 0.02, Side * HalfW * Pipe, Base + F.Clearance + 0.10), FVector(0.10, 0.07, 0.06), Metal);
		}
	}
	// Plates front and rear, a dashboard, a steering wheel and a seated driver.
	for (const bool bRear : {true, false})
	{
		if (!bRear) { AddBox(FVector(Front + 0.02, 0, Base + F.Clearance + 0.26), FVector(0.03, 0.46, 0.11), Plate); }
		UTextRenderComponent* Text = NewObject<UTextRenderComponent>(this);
		Text->SetupAttachment(Shell);
		Text->SetRelativeLocationAndRotation(FVector(bRear ? Rear - 0.025 : Front + 0.04, 0, bRear ? Base + F.Tail * 0.66 : Base + F.Clearance + 0.26) * 100.0, FRotator(0, bRear ? 180 : 0, 0));
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(7.5f);
		Text->SetTextRenderColor(FColor(8, 8, 10));
		Text->RegisterComponent();
		Plates.Add(Text);
	}
	const double SeatX = X((F.FrontRoof + F.RearRoof) / 2) + 0.35, SeatY = -HalfW * 0.42;
	AddBox(FVector(X(F.FrontBase) - 0.30, 0, Belt - 0.12), FVector(0.34, HalfW * 1.6, 0.20), Dark);
	SteeringWheel = NewObject<UStaticMeshComponent>(this);
	SteeringWheel->SetStaticMesh(CylinderMesh);
	SteeringWheel->SetMaterial(0, Dark);
	SteeringWheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SteeringWheel->SetupAttachment(Shell);
	SteeringWheel->SetRelativeLocation(FVector(SeatX + 0.42, SeatY, Belt + 0.02) * 100.0);
	SteeringWheel->SetRelativeScale3D(FVector(0.36, 0.36, 0.025));
	SteeringWheel->RegisterComponent();
	Driver = NewObject<USceneComponent>(this);
	Driver->SetupAttachment(Shell);
	Driver->RegisterComponent();
	DriverHead = NewObject<USceneComponent>(this);
	DriverHead->SetupAttachment(Driver);
	DriverHead->RegisterComponent();
	const auto Limb = [&](USceneComponent* To, UStaticMesh* Mesh, const FVector& At, const FVector& Size, const FLinearColor& Colour)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Mesh);
		C->SetMaterial(0, DroubMat::Make(this, TEXT("Plaster"), Colour));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(To);
		C->SetRelativeLocation(At * 100.0);
		C->SetRelativeScale3D(Size);
		C->RegisterComponent();
	};
	const FLinearColor Skin(0.42f, 0.25f, 0.16f), Shirt(0.05f, 0.20f, 0.13f);
	const double Seat = FMath::Max(Belt - 0.42, Base + F.Clearance + 0.12);
	Limb(Driver, CubeMesh, FVector(SeatX, SeatY, Seat + 0.30), FVector(0.24, 0.40, 0.56), Shirt);
	Limb(Driver, CubeMesh, FVector(SeatX + 0.25, SeatY, Seat + 0.02), FVector(0.50, 0.34, 0.15), FLinearColor(0.03f, 0.04f, 0.08f));
	for (const double K : {-0.15, 0.15}) { Limb(Driver, CubeMesh, FVector(SeatX + 0.24, SeatY + K, Belt - 0.02), FVector(0.40, 0.08, 0.08), Skin); }
	Limb(DriverHead, SphereMesh, FVector(SeatX + 0.02, SeatY, Seat + 0.74), FVector(0.20, 0.18, 0.25), Skin);
	EyeSpot = FVector(SeatX + 0.12, SeatY, FMath::Min(Seat + 0.76, Base + F.Roof - 0.14));
	SetOccupied(false);
	const FString Kind = UTF8_TO_TCHAR(S.body);
	if (Kind == TEXT("hatch") || Kind == TEXT("wagon"))
	{
		AddBox(FVector(X(F.RearRoof) - 0.10, 0, Roof + 0.01), FVector(0.24, RoofW * 1.9, 0.03), Dark);       // roof spoiler
	}
	if (Kind == TEXT("super") || Kind == TEXT("openwheel") || Kind == TEXT("prototype"))
	{
		AddBox(FVector(Rear + 0.18, 0, Base + F.Tail + 0.26), FVector(0.28, HalfW * 1.9, 0.03), Dark);
		for (const int32 Side : {-1, 1}) { AddBox(FVector(Rear + 0.20, Side * HalfW * 0.6, Base + F.Tail + 0.12), FVector(0.14, 0.03, 0.28), Dark); }
	}
	if (F.bOpen && Kind == TEXT("buggy"))
	{
		for (const int32 Side : {-1, 1}) { AddBox(FVector(X(0.36), Side * RoofW, (Belt + Roof) / 2), FVector(0.05, 0.05, F.Roof - F.Belt), Metal); }
		AddBox(FVector(X(0.36), 0, Roof), FVector(0.05, RoofW * 2, 0.05), Metal);
	}

	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Wheel = NewObject<UStaticMeshComponent>(this);
		Wheel->SetStaticMesh(CylinderMesh);
		Wheel->SetMaterial(0, Dark);
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheel->SetupAttachment(Box);
		Wheel->SetRelativeScale3D(FVector(S.wheelRadius * 2, S.wheelRadius * 2, 0.21));
		Wheel->RegisterComponent();
		Wheels.Add(Wheel);

		UStaticMeshComponent* Rim = NewObject<UStaticMeshComponent>(this);
		Rim->SetStaticMesh(CubeMesh);  // a square hub makes the rotation visible
		Rim->SetMaterial(0, Metal);
		Rim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rim->SetupAttachment(Wheel);
		Rim->SetRelativeScale3D(FVector(0.48, 0.48, 1.04));
		Rim->RegisterComponent();
	}

	for (const int32 Side : {-1, 1})
	{
		USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
		Lamp->SetupAttachment(Shell);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetRelativeLocation(FVector(Front + 0.05, Side * HalfW * 0.62, Base + F.Nose - 0.18) * 100.0);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
		Lamp->SetCastShadows(bPlayer && Side > 0);
		Lamp->SetVolumetricScatteringIntensity(2.f);
		Lamp->RegisterComponent();
		Headlights.Add(Lamp);
	}
}

void ADroubCar::Setup(const VehicleSpec& Spec, const FLinearColor& Paint, bool bPlayerCar)
{
	bPlayer = bPlayerCar;
	Sim = MakeUnique<VehicleSim>(Spec);
	BuildBody(Spec, Paint);
	Box->SetBoxExtent(FVector(BodyLength * 50.0, (Spec.track / 2 + 0.10) * 100.0, 38.0));
	Audio->Synth.p.cylinders = Spec.cylinders;
	Audio->bAllowSpatialization = !bPlayer;
	Audio->Initialize();
	Audio->SetVolumeMultiplier(bPlayer ? 0.8f : 0.35f);
	Audio->Start();
}

void ADroubCar::PlaceOnGround(const Vec3& Ground, double Yaw)
{
	Sim->place(Ground, Yaw);
	SetActorLocationAndRotation(FVector(Sim->pos.x, Sim->pos.y, Sim->pos.z) * 100.0, FRotator(0, FMath::RadiansToDegrees(Yaw), 0), false, nullptr, ETeleportType::TeleportPhysics);
	LastYaw = Yaw;
	bCameraReady = false;
}

void ADroubCar::SampleGround(GroundSample (&Out)[4]) const
{
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DroubWheel), false, this);
	for (int32 i = 0; i < 4; ++i)
	{
		const Vec3 W = Sim->wheelWorld(i);
		const FVector P(W.x * 100, W.y * 100, Sim->pos.z * 100);
		FHitResult Hit;
		Out[i] = GroundSample();
		if (GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0, 0, 60), P - FVector(0, 0, 300), Objects, Params))
		{
			Out[i].z = Hit.ImpactPoint.Z / 100.0;
			const UPrimitiveComponent* C = Hit.GetComponent();
			if (C && C->ComponentHasTag(TEXT("Grass"))) { Out[i].surface = Surface::Grass; }
			else if (C && C->ComponentHasTag(TEXT("Dirt"))) { Out[i].surface = Surface::Dirt; }
			else if (C && C->ComponentHasTag(TEXT("Sand"))) { Out[i].surface = Surface::Sand; }
			else if (C && C->ComponentHasTag(TEXT("Gravel"))) { Out[i].surface = Surface::Gravel; }
		}
		else
		{
			Out[i].hit = false;
		}
	}
}

void ADroubCar::StepCar(float Dt, const Inputs& In, double Wetness)
{
	if (!Sim) { return; }
	GroundSample Ground[4];
	SampleGround(Ground);
	Sim->step(Dt, In, Ground, Wetness);

	const double YawBefore = LastYaw;
	LastYaw = Sim->yaw;
	Signals.step(Dt, Sim->steerAngle / 0.6, wrapAngle(Sim->yaw - YawBefore));
	LastImpact = 0;

	const FRotator Rot(FMath::RadiansToDegrees(Sim->pitch), FMath::RadiansToDegrees(Sim->yaw), FMath::RadiansToDegrees(Sim->roll));
	const FVector Target = FVector(Sim->pos.x, Sim->pos.y, Sim->pos.z) * 100.0;
	FHitResult Hit;
	SetActorLocationAndRotation(Target, Rot, true, &Hit);
	if (Hit.bBlockingHit)
	{
		FVector N = Hit.Normal;
		N.Z = 0;
		if (N.Normalize())
		{
			const Vec3 Before = Sim->velocity();
			LastImpact = Sim->collide({N.X, N.Y, 0});
			if (ADroubCar* Other = Cast<ADroubCar>(Hit.GetActor()))
			{
				if (Other->Sim)
				{
					// Hand over what this car lost, scaled by mass.
					const Vec3 Lost = Before - Sim->velocity();
					Other->Sim->setVelocity(Other->Sim->velocity() + Lost * (0.6 * Sim->spec().mass / Other->Sim->spec().mass));
				}
			}
			const double Out = Hit.bStartPenetrating ? Hit.PenetrationDepth + 1.0 : 1.0;
			// Slide along the obstacle with the rest of this frame's movement.
			const FVector Rest = FVector::VectorPlaneProject(Target - GetActorLocation(), N);
			SetActorLocation(GetActorLocation() + N * Out, false);
			SetActorLocation(GetActorLocation() + FVector(Rest.X, Rest.Y, 0), true);
		}
		const FVector Now = GetActorLocation();
		Sim->pos.x = Now.X / 100.0;
		Sim->pos.y = Now.Y / 100.0;
		SetActorLocationAndRotation(FVector(Now.X, Now.Y, Target.Z), Rot, false);
	}
}

void ADroubCar::CycleLights()
{
	Lights = static_cast<EDroubLights>((static_cast<uint8>(Lights) + 1) % 4);
}

void ADroubCar::CycleCamera()
{
	CameraMode = static_cast<EDroubCamera>((static_cast<uint8>(CameraMode) + 1) % 4);
	bCameraReady = false;
}

void ADroubCar::UpdateVisuals(float Dt, bool bDark, bool bHighBeamHeld, bool bInTunnel)
{
	if (!Sim) { return; }
	const VehicleSim& S = *Sim;
	WheelSpin = FMath::Fmod(WheelSpin + S.vLong / S.spec().wheelRadius * Dt * 57.2958, 360.0);
	const double Sag = S.spec().mass * 9.81 / 4 / (FMath::Square(6.28319 * S.spec().suspHz) * S.spec().mass / 4);
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		const Vec3 O = S.wheelOffset(i);
		const double Z = -S.spec().cgHeight + FMath::Clamp(S.compression[i] - Sag, -0.12, S.spec().travel);
		const FQuat Steer(FVector::UpVector, i < 2 ? S.steerAngle : 0.0);
		const FQuat Spin(FVector::RightVector, FMath::DegreesToRadians(WheelSpin));
		const FQuat Lay(FVector::ForwardVector, UE_HALF_PI);  // cylinder axis to the axle
		Wheels[i]->SetRelativeLocationAndRotation(FVector(O.x, O.y, Z) * 100.0, Steer * Spin * Lay);
	}

	const bool bLow = AreHeadlightsOn(bDark || bInTunnel);
	const bool bHigh = bHighBeamHeld || Lights == EDroubLights::High;
	for (USpotLightComponent* Lamp : Headlights)
	{
		Lamp->SetVisibility(bLow || bHigh);
		Lamp->SetIntensity(bHigh ? 900.f : 320.f);
		Lamp->SetAttenuationRadius(bHigh ? 14000.f : 7000.f);
		Lamp->SetInnerConeAngle(bHigh ? 10.f : 16.f);
		Lamp->SetOuterConeAngle(bHigh ? 28.f : 38.f);
		Lamp->SetRelativeRotation(FRotator(bHigh ? -1.5f : -5.f, 0, 0));
	}
	LampMat->SetScalarParameterValue(TEXT("Emissive"), bHigh ? 60.f : bLow ? 25.f : 0.f);
	LampMat->SetVectorParameterValue(TEXT("Color"), bLow || bHigh ? FLinearColor(1.f, 0.95f, 0.85f) : FLinearColor(0.35f, 0.36f, 0.38f));
	const bool bBrake = S.brakeUsed > 0.05;
	BrakeMat->SetScalarParameterValue(TEXT("Emissive"), bBrake ? 30.f : bLow ? 5.f : 0.f);
	BrakeMat->SetVectorParameterValue(TEXT("Color"), bBrake ? FLinearColor(1.f, 0.02f, 0.01f) : FLinearColor(0.30f, 0.006f, 0.006f));
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bOn = Signals.lit(i ? 1 : -1);
		SignalMat[i]->SetScalarParameterValue(TEXT("Emissive"), bOn ? 28.f : 0.f);
		SignalMat[i]->SetVectorParameterValue(TEXT("Color"), bOn ? FLinearColor(1.f, 0.42f, 0.02f) : FLinearColor(0.45f, 0.16f, 0.01f));
	}
	SteeringWheel->SetRelativeRotation(FQuat(FVector::RightVector, -1.1) * FQuat(FVector::UpVector, S.steerAngle * 9.0));
	ReverseMat->SetScalarParameterValue(TEXT("Emissive"), S.reversing() ? 15.f : 0.f);

	AudioParams& P = Audio->Synth.p;
	P.rpm = S.rpm;
	P.load = S.throttleUsed;
	P.turbo = S.spec().turboBar > 0 ? S.turboBar / S.spec().turboBar : 0;
	P.skid = FMath::Max(FMath::Max(S.slip[0], S.slip[1]), FMath::Max(S.slip[2], S.slip[3]));
	P.wind = FMath::Clamp(S.speed() / 70.0, 0.0, 1.0);
	P.starter = S.starter > 0 ? 1.f : 0.f;
	P.muffle = bPlayer && CameraMode == EDroubCamera::Cockpit ? 1.f : 0.f;
	if (S.blowOff) { P.blow = true; }

	if (!bPlayer || !bOccupied) { return; }
	DriverHead->SetVisibility(CameraMode != EDroubCamera::Cockpit, true);  // the eyes sit where the head is
	LookIdle += Dt;
	if (RecenterDelay > 0 && LookIdle > RecenterDelay && S.speed() > 2)
	{
		LookYaw = FMath::FInterpTo(LookYaw, 0.f, Dt, 3.f);
		LookPitch = FMath::FInterpTo(LookPitch, 0.f, Dt, 3.f);
	}
	const float ViewYaw = LookYaw + (bBack ? 180.f : 0.f);
	const double Kmh = S.speedKmh();
	const FVector Fwd(FMath::Cos(S.yaw), FMath::Sin(S.yaw), 0);
	const FVector At = GetActorLocation();
	const double Nose = S.spec().wheelbase * (0.5 - S.spec().frontShare) + BodyLength / 2;
	if (CameraMode == EDroubCamera::Chase)
	{
		// Low and close behind the car; it falls back and widens a little with speed.
		const FVector Vel(S.velocity().x, S.velocity().y, 0);
		const FVector Dir = (Fwd * 0.75 + Vel.GetSafeNormal() * (Kmh > 15 && !S.reversing() ? 0.25 : 0.0)).GetSafeNormal();
		const FQuat Orbit(FVector::UpVector, FMath::DegreesToRadians(ViewYaw));
		const double Distance = (BodyLength * 50 + 285 + Kmh * 0.35) * ChaseDistance;
		const FVector Want = At - Orbit.RotateVector(Dir) * Distance + FVector(0, 0, 128 - LookPitch * 6.0);
		CameraPos = bCameraReady ? FMath::VInterpTo(CameraPos + Vel * 100 * Dt, Want, Dt, 9.f) : Want;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(DroubCamera), false, this);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 90), CameraPos, FCollisionObjectQueryParams(ECC_WorldStatic), Q)) { CameraPos = Hit.ImpactPoint + Hit.ImpactNormal * 15; }
		const FVector Aim = At + Orbit.RotateVector(Fwd) * 350 + FVector(0, 0, 55 + LookPitch * 2.0);
		Camera->SetWorldLocationAndRotation(CameraPos, (Aim - CameraPos).Rotation());
	}
	else
	{
		const FQuat Q = GetActorQuat();
		const FVector Local = CameraMode == EDroubCamera::Hood ? FVector(Nose * 45, 0, (RoofZ - 0.25) * 100)
			: CameraMode == EDroubCamera::Bumper ? FVector(Nose * 100 + 5, 0, -5)
			: EyeSpot * 100.0;
		// Shoulders limit how far the head turns; the held rear glance goes through the back window.
		const float Turn = CameraMode == EDroubCamera::Cockpit && !bBack ? FMath::Clamp(LookYaw, -125.f, 125.f) : ViewYaw;
		const FQuat Head = Q * FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn)) * FQuat(FVector::RightVector, -FMath::DegreesToRadians(FMath::Clamp(LookPitch, -45.f, 40.f)));
		Camera->SetWorldLocationAndRotation(At + Q.RotateVector(Local), Head);
	}
	bCameraReady = true;
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, 78.f + FMath::Clamp(static_cast<float>(Kmh) * 0.09f, 0.f, 18.f), Dt, 4.f));
}


void ADroubCar::Look(float YawDelta, float PitchDelta, float Dt, bool bRecenter, bool bLookBack)
{
	bBack = bLookBack;
	if (FMath::Abs(YawDelta) + FMath::Abs(PitchDelta) > 0.01f) { LookIdle = 0; }
	LookYaw = static_cast<float>(FMath::Fmod(LookYaw + YawDelta + 540.f, 360.f)) - 180.f;
	if (LookYaw < -180.f) { LookYaw += 360.f; }
	LookPitch = FMath::Clamp(LookPitch + PitchDelta, -45.f, 40.f);
	if (bRecenter) { LookYaw = LookPitch = 0; }
}

bool ADroubCar::DoorSpot(int32 Side, FVector& Ground) const
{
	if (!Sim) { return false; }
	const VehicleSim& S = *Sim;
	const Vec3 P = S.pos + S.forward() * (S.spec().wheelbase * 0.1) + S.right() * (Side * (S.spec().track / 2 + 0.75));
	const FVector From(P.x * 100, P.y * 100, S.pos.z * 100 + 40);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(DroubDoor), false, this);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, From, From - FVector(0, 0, 220), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) { return false; }
	const UPrimitiveComponent* C = Hit.GetComponent();
	if ((C && C->ComponentHasTag(TEXT("Sea"))) || FMath::Abs(Hit.ImpactPoint.Z / 100.0 - (S.pos.z - S.restHeight())) > 0.6) { return false; }
	Ground = Hit.ImpactPoint / 100.0;
	return !GetWorld()->OverlapBlockingTestByChannel(Hit.ImpactPoint + FVector(0, 0, 98), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30.f, 88.f), Q);
}

FVector ADroubCar::BootSpot() const
{
	const VehicleSim& S = *Sim;
	const Vec3 P = S.pos - S.forward() * (BodyLength / 2 + 0.4 - S.spec().wheelbase * (0.5 - S.spec().frontShare));
	return FVector(P.x, P.y, S.pos.z - S.restHeight());
}

void ADroubCar::SetOccupied(bool bInside)
{
	bOccupied = bInside;
	Driver->SetVisibility(bInside, true);
	bCameraReady = false;
	LookYaw = LookPitch = 0;
}

void ADroubCar::SetPlate(const FString& Text)
{
	for (UTextRenderComponent* P : Plates) { P->SetText(FText::FromString(Text)); }
}

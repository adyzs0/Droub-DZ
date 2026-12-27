#include "DroubWorldActor.h"
#include "DroubMaterials.h"
#include "DroubMesh.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

using namespace droub;

ADroubWorldActor::ADroubWorldActor()
{
	PrimaryActorTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	ConeMesh = Cone.Object;
	SphereMesh = Sphere.Object;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(SceneRoot);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(SceneRoot);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->bAtmosphereSunLight = true;
	Sun->AtmosphereSunLightIndex = 0;
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(SceneRoot);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	Moon->SetRelativeRotation(FRotator(-48, 130, 0));
	Moon->SetLightColor(FLinearColor(0.62f, 0.72f, 1.f));
	Moon->SetCastShadows(false);
	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(SceneRoot);
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(SceneRoot);
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(SceneRoot);
	Post->bUnbound = true;
	Post->Settings.bOverride_MotionBlurAmount = true;
	Post->Settings.MotionBlurAmount = 0.45f;
	Post->Settings.bOverride_BloomIntensity = true;
	Post->Settings.BloomIntensity = 0.35f;
	Post->Settings.bOverride_AmbientOcclusionIntensity = true;
	Post->Settings.AmbientOcclusionIntensity = 0.6f;
}

UHierarchicalInstancedStaticMeshComponent* ADroubWorldActor::Instances(UStaticMesh* Mesh, UMaterialInstanceDynamic* Mat, bool bCollision, bool bShadow)
{
	UHierarchicalInstancedStaticMeshComponent* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetMaterial(0, Mat);
	C->SetupAttachment(SceneRoot);
	C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	C->SetCollisionObjectType(ECC_WorldStatic);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	C->SetCastShadow(bShadow);
	C->RegisterComponent();
	return C;
}

UProceduralMeshComponent* ADroubWorldActor::NewMesh(bool bCollision, const TCHAR* SurfaceTag)
{
	UProceduralMeshComponent* M = NewObject<UProceduralMeshComponent>(this);
	M->SetupAttachment(SceneRoot);
	M->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	M->SetCollisionObjectType(ECC_WorldStatic);
	M->SetCollisionResponseToAllChannels(ECR_Block);
	M->bUseComplexAsSimpleCollision = true;
	M->ComponentTags.Add(SurfaceTag);
	M->RegisterComponent();
	return M;
}

void ADroubWorldActor::AddCube(UHierarchicalInstancedStaticMeshComponent* To, const FVector& CenterM, const FVector& SizeM, double YawRadians)
{
	To->AddInstance(FTransform(FQuat(FVector::UpVector, YawRadians), CenterM * 100.0, SizeM), true);
}

void ADroubWorldActor::AddSign(const FVector& Metres, float YawDegrees, const FString& Arabic, const FString& Latin, const FLinearColor& Back)
{
	// Slate shapes Arabic correctly, so signs use a widget instead of a text mesh.
	UWidgetComponent* W = NewObject<UWidgetComponent>(this);
	W->SetupAttachment(SceneRoot);
	W->SetWidgetSpace(EWidgetSpace::World);
	W->SetDrawSize(FVector2D(640, 240));
	W->SetTwoSided(true);
	W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	W->SetRelativeLocationAndRotation(Metres * 100.0, FRotator(0, YawDegrees, 0));
	W->SetRelativeScale3D(FVector(0.75));
	W->RegisterComponent();
	W->SetSlateWidget(
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(Back)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[ SNew(STextBlock).Text(FText::FromString(Arabic)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 60)).ColorAndOpacity(FLinearColor::White) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[ SNew(STextBlock).Text(FText::FromString(Latin)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 40)).ColorAndOpacity(FLinearColor::White) ]
		]);
}

static FVector ToM(const Vec3& P) { return FVector(P.x, P.y, P.z); }

// Line on a road, `Offset` metres to the right of the centre.
static TArray<FVector> OffsetLine(const std::vector<Vec3>& L, double Offset, double Lift)
{
	TArray<FVector> Out;
	for (size_t i = 0; i < L.size(); ++i)
	{
		const Vec3 A = L[i ? i - 1 : 0], B = L[i + 1 < L.size() ? i + 1 : i];
		FVector D = (ToM(B) - ToM(A)).GetSafeNormal2D();
		Out.Add(ToM(L[i]) + FVector(-D.Y, D.X, 0) * Offset + FVector(0, 0, Lift));
	}
	return Out;
}

static bool OnOtherRoad(const FirstDistrict& D, size_t Self, const FVector& P, double Margin)
{
	for (size_t r = 0; r < D.lines.size(); ++r)
	{
		if (r == Self) { continue; }
		const std::vector<Vec3>& L = D.lines[r];
		for (size_t i = 0; i + 1 < L.size(); ++i)
		{
			const Vec3 Q{P.X, P.Y, P.Z}, S = L[i + 1] - L[i];
			const double T = clamp01(dot2(Q - L[i], S) / std::max(1e-9, dot2(S, S)));
			const Vec3 C = L[i] + S * T;
			if (std::abs(C.z - P.Z) < 2.5 && len2(Q - C) < D.roads[r].width / 2 + Margin) { return true; }
		}
	}
	return false;
}

void ADroubWorldActor::BuildRoads(const FirstDistrict& D)
{
	UMaterialInstanceDynamic* Asphalt = DroubMat::Make(this, TEXT("Asphalt"), FLinearColor(0.045f, 0.046f, 0.050f));
	UMaterialInstanceDynamic* Paint = DroubMat::Make(this, TEXT("RoadPaint"), FLinearColor(0.75f, 0.75f, 0.72f));
	UMaterialInstanceDynamic* Concrete = DroubMat::Make(this, TEXT("Concrete"), FLinearColor(0.42f, 0.41f, 0.38f));
	UMaterialInstanceDynamic* Steel = DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.35f, 0.36f, 0.38f));
	WetMats.Append({Asphalt, Paint, Concrete});
	UHierarchicalInstancedStaticMeshComponent* Pillars = Instances(CylinderMesh, Concrete, true);
	UHierarchicalInstancedStaticMeshComponent* Posts = Instances(CylinderMesh, Steel, true);
	StreetLampMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(1.f, 0.72f, 0.40f));
	UHierarchicalInstancedStaticMeshComponent* Lamps = Instances(CubeMesh, StreetLampMat, false, false);

	const auto Ribbon = [](FFlatMesh& M, const TArray<FVector>& A, const TArray<FVector>& B, int32 i, const FVector& Out) { M.Quad(A[i], A[i + 1], B[i + 1], B[i], Out); };
	const FVector Up(0, 0, 1);
	for (size_t r = 0; r < D.roads.size(); ++r)
	{
		const Road& R = D.roads[r];
		const std::vector<Vec3>& L = D.lines[r];
		const double Half = R.width / 2, Lift = 0.004 * static_cast<double>(r);
		FFlatMesh Top, Lines, Walls;
		const auto Surfaces = [&](double Centre)
		{
			const TArray<FVector> A = OffsetLine(L, Centre - Half, Lift), B = OffsetLine(L, Centre + Half, Lift);
			for (int32 i = 0; i + 1 < A.Num(); ++i) { Ribbon(Top, A, B, i, Up); }
			const auto Stripe = [&](double At, double Width, bool bDashed)
			{
				const TArray<FVector> C = OffsetLine(L, Centre + At - Width / 2, 0.03), E = OffsetLine(L, Centre + At + Width / 2, 0.03);
				for (int32 i = 0; i + 1 < C.Num(); ++i)
				{
					if ((bDashed && i % 2) || OnOtherRoad(D, r, (C[i] + C[i + 1]) / 2, -0.3)) { continue; }
					// A dash covers half of its 8 m step.
					const double Cut = bDashed ? 0.5 : 1.0;
					Lines.Quad(C[i], FMath::Lerp(C[i], C[i + 1], Cut), FMath::Lerp(E[i], E[i + 1], Cut), E[i], Up);
				}
			};
			Stripe(-Half + 0.35, 0.18, false);
			Stripe(Half - 0.35, 0.18, false);
			if (R.highway) { Stripe(-Half / 3, 0.15, true); Stripe(Half / 3, 0.15, true); }
			else { Stripe(0, 0.13, true); }
		};
		Surfaces(0);
		if (R.highway) { Surfaces(16); }  // the opposite carriageway, scenery only behind the barrier

		// Concrete safety barrier along the expressway and on the flyover.
		const auto Barrier = [&](double Offset)
		{
			const TArray<FVector> In0 = OffsetLine(L, Offset - 0.30, 0), In1 = OffsetLine(L, Offset - 0.10, 0.9), Out1 = OffsetLine(L, Offset + 0.10, 0.9), Out0 = OffsetLine(L, Offset + 0.30, 0);
			for (int32 i = 0; i + 1 < In0.Num(); ++i)
			{
				const FVector Mid = (In0[i] + In0[i + 1]) / 2;
				const bool bRaised = Mid.Z > 0.6;
				if ((!R.highway && !bRaised) || OnOtherRoad(D, r, Mid, 1.5) || i < 2 || i + 4 > In0.Num()) { continue; }
				const FVector Side = (Out0[i] - In0[i]).GetSafeNormal();
				Ribbon(Walls, In0, In1, i, -Side);
				Ribbon(Walls, In1, Out1, i, Up);
				Ribbon(Walls, Out1, Out0, i, Side);
				Walls.Quad(In0[i], In1[i], Out1[i], Out0[i], (In0[i] - In0[i + 1]).GetSafeNormal());
				Walls.Quad(In0[i + 1], In1[i + 1], Out1[i + 1], Out0[i + 1], (In0[i + 1] - In0[i]).GetSafeNormal());
			}
		};
		Barrier(-Half - 0.45);
		Barrier(Half + 0.45);
		if (R.highway) { Barrier(16 + Half + 0.45); }

		// Deck underside and pillars where the road is raised.
		const TArray<FVector> A = OffsetLine(L, -Half - 0.8, -0.02), B = OffsetLine(L, Half + 0.8, -0.02);
		for (int32 i = 0; i + 1 < A.Num(); ++i)
		{
			if (A[i].Z < 0.3 && A[i + 1].Z < 0.3) { continue; }
			const FVector Drop(0, 0, -FMath::Min(0.9, A[i].Z + 0.2)), Drop2(0, 0, -FMath::Min(0.9, A[i + 1].Z + 0.2)), Side = (B[i] - A[i]).GetSafeNormal();
			Walls.Quad(A[i] + Drop, A[i + 1] + Drop2, B[i + 1] + Drop2, B[i] + Drop, -Up);
			Walls.Quad(A[i], A[i + 1], A[i + 1] + Drop2, A[i] + Drop, -Side);
			Walls.Quad(B[i], B[i + 1], B[i + 1] + Drop2, B[i] + Drop, Side);
			const FVector C = ToM(L[i]);
			if (i % 3 == 0 && C.Z > 2 && !OnOtherRoad(D, r, FVector(C.X, C.Y, 0), 2.5))
			{
				Pillars->AddInstance(FTransform(FQuat::Identity, FVector(C.X, C.Y, C.Z / 2 - 0.4) * 100, FVector(1.4, 1.4, C.Z - 0.8)), true);
			}
		}
		Top.Commit(NewMesh(true, TEXT("Asphalt")), 0, Asphalt, true);
		Lines.Commit(NewMesh(false, TEXT("Paint")), 0, Paint);
		if (Walls.V.Num() > 0) { Walls.Commit(NewMesh(true, TEXT("Concrete")), 0, Concrete, true); }

		// Street lamps
		const TArray<FVector> Edge = OffsetLine(L, -Half - 1.3, 0), Arm = OffsetLine(L, -Half + 0.6, 0);
		for (int32 i = 2; i + 2 < Edge.Num(); i += 4)
		{
			if (OnOtherRoad(D, r, Edge[i], 1.0) || FVector::Dist2D(Edge[i], ToM(D.underpass)) < 18) { continue; }
			Posts->AddInstance(FTransform(FQuat::Identity, (Edge[i] + FVector(0, 0, 3.6)) * 100, FVector(0.14, 0.14, 7.2)), true);
			const FVector Head = Arm[i] + FVector(0, 0, 7.1);
			const FVector Dir = Arm[i] - Edge[i];
			AddCube(Lamps, Head, FVector(1.1, 0.28, 0.10), FMath::Atan2(Dir.Y, Dir.X));
			LampPoints.Add(Head - FVector(0, 0, 0.3));
		}
	}

	// Closed underpass walls below the flyover.
	TunnelCenter = ToM(D.underpass);
	UHierarchicalInstancedStaticMeshComponent* Tunnel = Instances(CubeMesh, Concrete, true);
	Path P;
	P.set(D.lines[0]);
	const double Mid = P.project(D.underpass);
	for (double S = Mid - 20; S < Mid + 20; S += 4)
	{
		const double H = P.heading(S + 2);
		const FVector C = ToM(P.at(S + 2)), Side(-FMath::Sin(H), FMath::Cos(H), 0);
		for (const double K : {-1.0, 1.0}) { AddCube(Tunnel, C + Side * K * 5.6 + FVector(0, 0, 2.9), FVector(4.3, 0.5, 5.8), H); }
		AddCube(Tunnel, C + FVector(0, 0, 5.9), FVector(4.3, 11.7, 0.35), H);
	}
}

void ADroubWorldActor::BuildTown(const FirstDistrict& D)
{
	FRandomStream Rng(10);
	const FLinearColor Walls[] = {FLinearColor(0.72f, 0.64f, 0.52f), FLinearColor(0.80f, 0.76f, 0.68f), FLinearColor(0.60f, 0.42f, 0.30f), FLinearColor(0.70f, 0.68f, 0.62f), FLinearColor(0.52f, 0.56f, 0.55f)};
	TArray<UHierarchicalInstancedStaticMeshComponent*> Blocks;
	for (const FLinearColor& C : Walls) { Blocks.Add(Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), C), true)); }
	WindowMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.05f, 0.06f, 0.08f));
	UHierarchicalInstancedStaticMeshComponent* Lit = Instances(CubeMesh, WindowMat, false, false);
	UHierarchicalInstancedStaticMeshComponent* Unlit = Instances(CubeMesh, DroubMat::Make(this, TEXT("Glass"), FLinearColor(0.03f, 0.035f, 0.045f)), false, false);
	UHierarchicalInstancedStaticMeshComponent* Shutters = Instances(CubeMesh, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.08f, 0.22f, 0.32f)), false);
	UHierarchicalInstancedStaticMeshComponent* Trim = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.85f, 0.83f, 0.78f)), false);
	UHierarchicalInstancedStaticMeshComponent* Trunks = Instances(CylinderMesh, DroubMat::Make(this, TEXT("Bark"), FLinearColor(0.11f, 0.075f, 0.05f)), true);
	UHierarchicalInstancedStaticMeshComponent* Olive = Instances(SphereMesh, DroubMat::Make(this, TEXT("Leaves"), FLinearColor(0.10f, 0.15f, 0.07f)), false);
	UHierarchicalInstancedStaticMeshComponent* Cypress = Instances(ConeMesh, DroubMat::Make(this, TEXT("Leaves"), FLinearColor(0.035f, 0.085f, 0.04f)), false);

	TArray<FVector> Taken;
	for (size_t r = 0; r < D.lines.size(); ++r)
	{
		const std::vector<Vec3>& L = D.lines[r];
		for (size_t i = 1; i + 1 < L.size(); i += 2)
		{
			const FVector P = ToM(L[i]);
			const FVector Dir = (ToM(L[i + 1]) - P).GetSafeNormal2D();
			const double Yaw = FMath::Atan2(Dir.Y, Dir.X);
			for (const double Side : {-1.0, 1.0})
			{
				const FVector Right = FVector(-Dir.Y, Dir.X, 0) * Side;
				const double W = Rng.FRandRange(11, 16), Depth = Rng.FRandRange(10, 14);
				const int32 Floors = Rng.RandRange(2, D.roads[r].highway ? 7 : 4);
				const double H = Floors * 3.1 + 0.6;
				const double Away = D.roads[r].width / 2 + (D.roads[r].highway ? (Side > 0 ? 34 : 18) : 5) + Depth / 2;
				const FVector C(P.X + Right.X * Away, P.Y + Right.Y * Away, 0);
				const double Clear = D.clearance({C.X, C.Y, 0});
				bool bFree = P.Z < 1 && Clear > FMath::Max(W, Depth) * 0.62 + 2 && FVector::Dist2D(C, ToM(D.courtyard)) > 55 && FVector::Dist2D(C, FVector::ZeroVector) > 24;
				for (const FVector& T : Taken) { bFree = bFree && FVector::Dist2D(T, C) > 17; }
				if (bFree)
				{
					Taken.Add(C);
					AddCube(Blocks[Rng.RandRange(0, 4)], C + FVector(0, 0, H / 2), FVector(W, Depth, H), Yaw);
					AddCube(Trim, C + FVector(0, 0, H + 0.15), FVector(W + 0.5, Depth + 0.5, 0.3), Yaw);
					const FVector Face = C - Right * (Depth / 2 + 0.03);
					for (int32 f = 0; f < Floors; ++f)
					{
						for (double X = -W / 2 + 1.8; X < W / 2 - 1; X += 2.9)
						{
							const FVector At = Face + Dir * X + FVector(0, 0, f * 3.1 + 1.75);
							if (f == 0) { AddCube(Shutters, At - FVector(0, 0, 0.35), FVector(2.2, 0.10, 2.5), Yaw); }
							else { AddCube(Rng.FRand() < 0.45f ? Lit : Unlit, At, FVector(1.25, 0.10, 1.35), Yaw); }
						}
						if (f > 0 && f % 2) { AddCube(Trim, Face - Right * 0.5 + FVector(0, 0, f * 3.1 + 0.25), FVector(W * 0.45, 1.0, 0.12), Yaw); }  // balcony
					}
				}
				else if (P.Z < 1)
				{
					const FVector T = P + Right * (D.roads[r].width / 2 + (D.roads[r].highway && Side > 0 ? 28 : 5) + Rng.FRandRange(0, 5));
					if (D.clearance({T.X, T.Y, 0}) > 2.5 && FVector::Dist2D(T, ToM(D.courtyard)) > 38 && T.Size2D() > 16 && !(D.roads[r].highway && Side < 0 && OnOtherRoad(D, r, T, 3)))
					{
						const double S = Rng.FRandRange(0.8, 1.3);
						Trunks->AddInstance(FTransform(FQuat::Identity, (T + FVector(0, 0, 1.1 * S)) * 100, FVector(0.28 * S, 0.28 * S, 2.2 * S)), true);
						if (Rng.FRand() < 0.6f) { Olive->AddInstance(FTransform(FQuat::Identity, (T + FVector(0, 0, 3.2 * S)) * 100, FVector(3.4 * S, 3.4 * S, 2.6 * S)), true); }
						else { Cypress->AddInstance(FTransform(FQuat::Identity, (T + FVector(0, 0, 4.6 * S)) * 100, FVector(2.0 * S, 2.0 * S, 7.0 * S)), true); }
					}
				}
			}
		}
	}
}

void ADroubWorldActor::BuildGarageAndCourtyard(const FirstDistrict& D)
{
	UMaterialInstanceDynamic* Concrete = DroubMat::Make(this, TEXT("Concrete"), FLinearColor(0.34f, 0.33f, 0.31f));
	WetMats.Add(Concrete);
	UHierarchicalInstancedStaticMeshComponent* Slab = Instances(CubeMesh, Concrete, true);
	UHierarchicalInstancedStaticMeshComponent* Wall = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.70f, 0.60f, 0.46f)), true);
	// Garage: the car waits inside, nose towards +X.
	AddCube(Slab, FVector(-6, 0, -0.10), FVector(16, 11, 0.2));
	AddCube(Wall, FVector(-13, 0, 2), FVector(0.4, 9, 4));
	AddCube(Wall, FVector(-6.5, -4.4, 2), FVector(13, 0.4, 4));
	AddCube(Wall, FVector(-6.5, 4.4, 2), FVector(13, 0.4, 4));
	AddCube(Wall, FVector(-6.5, 0, 4.2), FVector(13.6, 9.4, 0.4));
	Shutter = NewObject<UStaticMeshComponent>(this);
	Shutter->SetStaticMesh(CubeMesh);
	Shutter->SetMaterial(0, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.10f, 0.26f, 0.42f)));
	Shutter->SetupAttachment(SceneRoot);
	Shutter->SetMobility(EComponentMobility::Movable);
	Shutter->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shutter->RegisterComponent();
	SetShutter(0);
	UPointLightComponent* Bulb = NewObject<UPointLightComponent>(this);
	Bulb->SetupAttachment(SceneRoot);
	Bulb->SetRelativeLocation(FVector(-800, 0, 370));
	Bulb->SetIntensityUnits(ELightUnits::Candelas);
	Bulb->SetIntensity(18.f);
	Bulb->SetAttenuationRadius(1100.f);
	Bulb->SetLightColor(FLinearColor(1.f, 0.78f, 0.52f));
	Bulb->RegisterComponent();
	AddSign(FVector(0.3, 0, 5.4), 0, TEXT("كراج الحومة"), TEXT("GARAGE"), FLinearColor(0.35f, 0.05f, 0.03f));

	// Workshop courtyard north of the junction, with an original painted mural.
	const FVector C = ToM(D.courtyard) + FVector(-12, -33, 0);
	AddCube(Slab, C + FVector(0, 4, -0.105), FVector(56, 46, 0.2));
	AddCube(Wall, C + FVector(0, -17, 2.6), FVector(52, 0.5, 5.2));
	const FLinearColor Mural[] = {FLinearColor(0.02f, 0.25f, 0.20f), FLinearColor(0.80f, 0.42f, 0.05f), FLinearColor(0.75f, 0.70f, 0.55f), FLinearColor(0.05f, 0.20f, 0.45f)};
	TArray<UHierarchicalInstancedStaticMeshComponent*> Tiles;
	for (const FLinearColor& M : Mural) { Tiles.Add(Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), M), false)); }
	for (int32 x = 0; x < 34; ++x)
	{
		for (int32 z = 0; z < 6; ++z)
		{
			// Mountain ridge pattern below a banded sky.
			const double Ridge = 2.2 + 1.6 * FMath::Sin(x * 0.45) + 0.9 * FMath::Sin(x * 1.1);
			const int32 K = z < Ridge ? (z + x / 3) % 2 == 0 ? 0 : 3 : z - Ridge < 1.2 ? 1 : 2;
			AddCube(Tiles[K], C + FVector(-16.5 + x, -16.7, 0.7 + z * 0.75), FVector(0.94, 0.12, 0.70));
		}
	}
	AddSign(C + FVector(0, -16.4, 6.3), 90, TEXT("حومة الورشات"), TEXT("ATELIERS"), FLinearColor(0.02f, 0.12f, 0.10f));
	AddSign(FVector(150, 8.5, 3.6), 180, TEXT("البويرة"), TEXT("BOUIRA  10"), FLinearColor(0.01f, 0.08f, 0.32f));
	AddSign(ToM(D.courtyard) + FVector(70, -16, 5.2), 158, TEXT("الطريق السريع"), TEXT("EXPRESSWAY"), FLinearColor(0.01f, 0.08f, 0.32f));

	UHierarchicalInstancedStaticMeshComponent* Marker = Instances(CylinderMesh, DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.05f, 0.9f, 0.45f), 12.f), false, false);
	for (int32 i = 0; i < 12; ++i)
	{
		const double A = i * UE_TWO_PI / 12;
		Marker->AddInstance(FTransform(FQuat::Identity, (ToM(D.courtyard) + FVector(FMath::Cos(A) * 12, FMath::Sin(A) * 12, 0.03)) * 100, FVector(0.9, 0.9, 0.04)), true);
	}
}

void ADroubWorldActor::BuildMountains()
{
	// Djurdjura silhouette to the north (-Y), original shape.
	FFlatMesh Rock, Snow;
	const auto Height = [](double X, int32 Row) { return (Row == 0 ? 0.0 : Row == 1 ? 260.0 : 900.0) * (0.72 + 0.28 * FMath::Sin(X * 0.0011) + 0.20 * FMath::Sin(X * 0.0037 + Row) + 0.10 * FMath::Sin(X * 0.0113)); };
	for (double X = -14000; X < 14000; X += 350)
	{
		for (int32 Row = 0; Row < 2; ++Row)
		{
			const auto P = [&](double Px, int32 Rw) { return FVector(Px, -4200 - Rw * 1700, Height(Px, Rw) - 3); };
			(Row == 1 ? Snow : Rock).Quad(P(X, Row), P(X + 350, Row), P(X + 350, Row + 1), P(X, Row + 1), FVector(0, 1, 1));
		}
	}
	UProceduralMeshComponent* M = NewMesh(false, TEXT("Rock"));
	Rock.Commit(M, 0, DroubMat::Make(this, TEXT("Rock"), FLinearColor(0.10f, 0.12f, 0.08f)));
	Snow.Commit(M, 1, DroubMat::Make(this, TEXT("Rock"), FLinearColor(0.26f, 0.25f, 0.24f)));
	M->SetCastShadow(false);
}

void ADroubWorldActor::Build(const FirstDistrict& D)
{
	UStaticMeshComponent* Ground = NewObject<UStaticMeshComponent>(this);
	Ground->SetStaticMesh(CubeMesh);
	Ground->SetMaterial(0, DroubMat::Make(this, TEXT("Ground"), FLinearColor(0.16f, 0.14f, 0.085f)));
	Ground->SetupAttachment(SceneRoot);
	Ground->SetRelativeLocation(FVector(40000, 20000, -60));
	Ground->SetRelativeScale3D(FVector(9000, 9000, 1));  // top at -0.10 m
	Ground->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Ground->SetCollisionObjectType(ECC_WorldStatic);
	Ground->ComponentTags.Add(TEXT("Grass"));
	Ground->RegisterComponent();

	BuildRoads(D);
	BuildTown(D);
	BuildGarageAndCourtyard(D);
	BuildMountains();

	Rain = Instances(CubeMesh, DroubMat::Make(this, TEXT("Rain"), FLinearColor(0.55f, 0.6f, 0.68f)), false, false);
	Rain->SetMobility(EComponentMobility::Movable);
	Rain->SetUsingAbsoluteLocation(true);
	FRandomStream Rng(7);
	for (int32 i = 0; i < 700; ++i)
	{
		const FVector P(Rng.FRandRange(-1400, 1400), Rng.FRandRange(-1400, 1400), Rng.FRandRange(0, 900));
		for (const double Z : {0.0, 900.0}) { Rain->AddInstance(FTransform(FQuat::Identity, P + FVector(0, 0, Z), FVector(0.006, 0.006, 0.45))); }  // two stacked copies wrap seamlessly
	}
	for (int32 i = 0; i < 10; ++i)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(SceneRoot);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(55.f);
		Light->SetAttenuationRadius(2600.f);
		Light->SetLightColor(FLinearColor(1.f, 0.72f, 0.40f));
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		LampPool.Add(Light);
	}
}

void ADroubWorldActor::SetShutter(float Open)
{
	if (!Shutter) { return; }
	const float H = FMath::Max(0.05f, 4.f * (1.f - Open));
	Shutter->SetRelativeLocation(FVector(10, 0, (4.f - H / 2) * 100));
	Shutter->SetRelativeScale3D(FVector(0.08, 8.5, H));
}

bool ADroubWorldActor::IsInTunnel(const FVector& P) const
{
	return FVector::Dist2D(P / 100.0, TunnelCenter) < 21 && P.Z < 450;
}

void ADroubWorldActor::SetDetail(int32 Level)
{
	if (Detail == Level) { return; }
	Detail = Level;
	Fog->SetVolumetricFog(Level > 0);
}

void ADroubWorldActor::UpdateSky(float Dt, const WorldClock& Clock, const Weather& Weather, const FVector& Viewer)
{
	const double S = Clock.sun();
	const double T = (Clock.minutes - 360) / 750.0;  // 0 at sunrise in the east (+X), 1 at sunset in the west
	const double Elevation = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(S, -1.0, 1.0))) * 0.75;
	const double Azimuth = 180.0 + FMath::Clamp(T, -0.2, 1.2) * 180.0;
	Sun->SetWorldRotation(FRotator(-Elevation, Azimuth, 0));
	const float Cover = static_cast<float>(1.0 - 0.85 * Weather.cloud);
	Sun->SetIntensity(static_cast<float>(FMath::Clamp(S * 6 + 0.25, 0.0, 1.0)) * 10.f * Cover);
	Flash = FMath::Max(0.f, Flash - Dt * 5);
	if (weatherById(Weather.target).thunder && (ThunderTimer -= Dt) < 0)
	{
		Flash = 1;
		ThunderTimer = FMath::FRandRange(7.f, 18.f);
	}
	Moon->SetIntensity((S < 0 ? 0.12f : 0.f) + Flash * 6.f);

	Fog->SetFogDensity(static_cast<float>(0.006 + Weather.fog * 0.09 + Weather.dust * 0.05 + Weather.rain * 0.015));
	Fog->SetFogInscatteringColor(FLinearColor(0.f, 0.f, 0.f));

	const bool bLamps = Clock.lampsOn();
	StreetLampMat->SetScalarParameterValue(TEXT("Emissive"), bLamps ? 35.f : 0.f);
	const bool bAwake = Clock.minutes > 17.5 * 60 || Clock.minutes < 60;
	const bool bWindows = bLamps && bAwake;
	WindowMat->SetScalarParameterValue(TEXT("Emissive"), bWindows ? 6.f : 0.f);
	WindowMat->SetVectorParameterValue(TEXT("Color"), bWindows ? FLinearColor(1.f, 0.66f, 0.34f) : FLinearColor(0.05f, 0.06f, 0.08f));
	for (UMaterialInstanceDynamic* M : WetMats) { M->SetScalarParameterValue(TEXT("Wetness"), static_cast<float>(Weather.wetness)); }

	if ((LampTimer -= Dt) < 0)
	{
		LampTimer = 0.2f;
		const FVector V = Viewer / 100.0;
		TArray<FVector> Near = LampPoints;
		Near.Sort([&V](const FVector& A, const FVector& B) { return FVector::DistSquared(A, V) < FVector::DistSquared(B, V); });
		for (int32 i = 0; i < LampPool.Num() && i < Near.Num(); ++i)
		{
			LampPool[i]->SetWorldLocation(Near[i] * 100.0);
			LampPool[i]->SetVisibility(bLamps && i < (Detail == 0 ? 4 : 10));
		}
	}

	const bool bRain = Weather.rain > 0.08 && !IsInTunnel(Viewer);
	Rain->SetVisibility(bRain);
	if (bRain)
	{
		RainFall = FMath::Fmod(RainFall + Dt * 1100.f, 900.f);
		Rain->SetWorldLocation(Viewer + FVector(0, 0, -250 - RainFall));
	}
}

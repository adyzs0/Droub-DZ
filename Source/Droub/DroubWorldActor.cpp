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
static double Degrees(double Radians) { return FMath::RadiansToDegrees(Radians); }

// Line beside a road, `Offset` metres to the right of the centre.
static TArray<FVector> OffsetLine(const std::vector<Vec3>& L, double Offset, double Lift)
{
	TArray<FVector> Out;
	for (size_t i = 0; i < L.size(); ++i)
	{
		const FVector In = (ToM(L[i]) - ToM(L[i ? i - 1 : 0])).GetSafeNormal2D(), Next = (ToM(L[i + 1 < L.size() ? i + 1 : i]) - ToM(L[i])).GetSafeNormal2D();
		const FVector D = (In + Next).GetSafeNormal2D();
		// Keep the full width through a bend, without long spikes at sharp corners.
		const double Along = FMath::Max(FVector::DotProduct(D, i ? In : Next), 0.6);
		Out.Add(ToM(L[i]) + FVector(-D.Y, D.X, 0) * (Offset / Along) + FVector(0, 0, Lift));
	}
	return Out;
}

static std::vector<Vec3> WayLine(const algiers::Way& W, const int* Nodes)
{
	std::vector<Vec3> L;
	for (int32 i = 0; i < W.count; ++i) { L.push_back(AlgiersCity::node(Nodes[W.first + i])); }
	return L;
}

static bool InPlot(const FVector& P, double Margin)
{
	for (const algiers::Place& Q : algiers::kPlaces)
	{
		if (Q.wide > 0 && FVector::Dist2D(P, FVector(Q.x / 100.0, Q.y / 100.0, 0)) < Q.deep / 2 + Q.back + Margin) { return true; }
	}
	return false;
}

void ADroubWorldActor::Put(UHierarchicalInstancedStaticMeshComponent* To, const algiers::Place& P, double Ahead, double Side, double Z, const FVector& SizeM)
{
	const Vec3 At = AlgiersCity::at(P, Ahead, Side);
	AddCube(To, FVector(At.x, At.y, Z), SizeM, P.yaw);
}

UStaticMeshComponent* ADroubWorldActor::MovingBox(const FLinearColor& Color, bool bCollision)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(CubeMesh);
	C->SetMaterial(0, DroubMat::Make(this, TEXT("Metal"), Color));
	C->SetupAttachment(SceneRoot);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	C->SetCollisionObjectType(ECC_WorldStatic);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	C->RegisterComponent();
	return C;
}

void ADroubWorldActor::AddBulb(const FVector& Metres, float Candela, float RadiusM)
{
	UPointLightComponent* Bulb = NewObject<UPointLightComponent>(this);
	Bulb->SetupAttachment(SceneRoot);
	Bulb->SetRelativeLocation(Metres * 100.0);
	Bulb->SetIntensityUnits(ELightUnits::Candelas);
	Bulb->SetIntensity(Candela);
	Bulb->SetAttenuationRadius(RadiusM * 100.f);
	Bulb->SetLightColor(FLinearColor(1.f, 0.78f, 0.52f));
	Bulb->RegisterComponent();
}

// Standing figure, a stand-in until real character art exists.
void ADroubWorldActor::AddPerson(const FVector& Feet, double Yaw, const FLinearColor& Top, const FLinearColor& Trousers)
{
	UHierarchicalInstancedStaticMeshComponent* Skin = Instances(SphereMesh, DroubMat::Make(this, TEXT("Plastic"), FLinearColor(0.42f, 0.25f, 0.16f)), false);
	UHierarchicalInstancedStaticMeshComponent* Shirt = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), Top), true);
	UHierarchicalInstancedStaticMeshComponent* Legs = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), Trousers), true);
	const FVector Side(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0);
	Skin->AddInstance(FTransform(FQuat::Identity, (Feet + FVector(0, 0, 1.60)) * 100, FVector(0.20, 0.18, 0.25)), true);
	AddCube(Shirt, Feet + FVector(0, 0, 1.15), FVector(0.24, 0.42, 0.62), Yaw);
	for (const double K : {-1.0, 1.0})
	{
		AddCube(Shirt, Feet + Side * (K * 0.27) + FVector(0, 0, 1.12), FVector(0.12, 0.11, 0.60), Yaw);
		AddCube(Legs, Feet + Side * (K * 0.11) + FVector(0, 0, 0.43), FVector(0.17, 0.16, 0.86), Yaw);
	}
}

void ADroubWorldActor::BuildGround()
{
	FFlatMesh Earth, Sand;
	const FVector Up(0, 0, 1);
	double X0 = 1e9, X1 = -1e9, Y0 = 1e9, Y1 = -1e9;
	const double Top = -0.05, Low = -4;
	for (const algiers::Land& L : algiers::kLand)
	{
		const double Y2 = L.y + algiers::kLandCell;
		X0 = FMath::Min(X0, static_cast<double>(L.x)); X1 = FMath::Max(X1, static_cast<double>(L.x2));
		Y0 = FMath::Min(Y0, static_cast<double>(L.y)); Y1 = FMath::Max(Y1, Y2);
		const FVector A(L.x, L.y, Top), B(L.x2, L.y, Top), C(L.x2, Y2, Top), D(L.x, Y2, Top), Down(0, 0, Low - Top);
		FFlatMesh& M = L.kind == 2 ? Sand : Earth;
		M.Quad(A, B, C, D, Up);
		// Quay walls down to the sea bed; the ones between two strips of land stay hidden.
		M.Quad(A, B, B + Down, A + Down, FVector(0, -1, 0));
		M.Quad(D, C, C + Down, D + Down, FVector(0, 1, 0));
		M.Quad(A, D, D + Down, A + Down, FVector(-1, 0, 0));
		M.Quad(B, C, C + Down, B + Down, FVector(1, 0, 0));
	}
	Earth.Commit(NewMesh(true, TEXT("Dirt")), 0, DroubMat::Make(this, TEXT("Ground"), FLinearColor(0.19f, 0.17f, 0.13f)), true);
	Sand.Commit(NewMesh(true, TEXT("Sand")), 0, DroubMat::Make(this, TEXT("Ground"), FLinearColor(0.55f, 0.46f, 0.31f)), true);

	// Sea, with a solid bed underneath so nothing falls out of the world.
	UStaticMeshComponent* Sea = MovingBox(FLinearColor(0.01f, 0.06f, 0.09f), false);
	Sea->SetMaterial(0, DroubMat::Make(this, TEXT("Glass"), FLinearColor(0.008f, 0.05f, 0.075f)));
	Sea->SetRelativeLocation(FVector((X0 + X1) * 50, (Y0 + Y1) * 50, -210));
	Sea->SetRelativeScale3D(FVector(X1 - X0 + 16000, Y1 - Y0 + 16000, 0.2));
	UStaticMeshComponent* Bed = MovingBox(FLinearColor(0.05f, 0.05f, 0.04f), true);
	Bed->ComponentTags.Add(TEXT("Sea"));
	Bed->SetRelativeLocation(FVector((X0 + X1) * 50, (Y0 + Y1) * 50, -450));
	Bed->SetRelativeScale3D(FVector(X1 - X0 + 4000, Y1 - Y0 + 4000, 1));

	// The imported area ends at visible roadworks fencing, not at an invisible wall.
	UHierarchicalInstancedStaticMeshComponent* Fence = Instances(CubeMesh, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.10f, 0.28f, 0.42f)), true);
	for (const double X : {X0 + 1, X1 - 1}) { AddCube(Fence, FVector(X, (Y0 + Y1) / 2, 1.4), FVector(0.3, Y1 - Y0, 3.2)); }
	AddCube(Fence, FVector((X0 + X1) / 2, Y1 - 1, 1.4), FVector(X1 - X0, 0.3, 3.2));
}

void ADroubWorldActor::BuildRoads(const AlgiersCity& City)
{
	UMaterialInstanceDynamic* Asphalt = DroubMat::Make(this, TEXT("Asphalt"), FLinearColor(0.045f, 0.046f, 0.050f));
	UMaterialInstanceDynamic* Paint = DroubMat::Make(this, TEXT("RoadPaint"), FLinearColor(0.75f, 0.75f, 0.72f));
	UMaterialInstanceDynamic* Concrete = DroubMat::Make(this, TEXT("Concrete"), FLinearColor(0.42f, 0.41f, 0.38f));
	WetMats.Append({Asphalt, Paint, Concrete});
	UHierarchicalInstancedStaticMeshComponent* Pillars = Instances(CylinderMesh, Concrete, true);
	UHierarchicalInstancedStaticMeshComponent* Posts = Instances(CylinderMesh, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.35f, 0.36f, 0.38f)), true);
	StreetLampMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(1.f, 0.72f, 0.40f));
	UHierarchicalInstancedStaticMeshComponent* Lamps = Instances(CubeMesh, StreetLampMat, false, false);
	const FVector Up(0, 0, 1);

	// One mesh per 600 m square, so far parts of the city can be culled.
	struct FChunk { FFlatMesh Top, Lines, Walls; };
	std::map<std::pair<int32, int32>, FChunk> Chunks;
	const auto Free = [&City](const FVector& P, double Margin) { return City.nearest({P.X, P.Y, P.Z}).off > Margin; };

	for (const algiers::Way& W : algiers::kWays)
	{
		const std::vector<Vec3> L = WayLine(W, algiers::kWayNodes);
		FChunk& Out = Chunks[{static_cast<int32>(std::floor(L[0].x / 600)), static_cast<int32>(std::floor(L[0].y / 600))}];
		const double Half = W.width / 2, Lift = 0.010 + 0.004 * (12 - W.cls);  // the bigger road lies on top at a junction
		const TArray<FVector> A = OffsetLine(L, -Half, Lift), B = OffsetLine(L, Half, Lift);
		for (int32 i = 0; i + 1 < A.Num(); ++i) { Out.Top.Quad(A[i], A[i + 1], B[i + 1], B[i], Up); }
		// Rounded ends close the gaps between streets that meet at an angle.
		for (const Vec3& E : {L.front(), L.back()})
		{
			const FVector C = ToM(E) + FVector(0, 0, Lift - 0.002);
			const auto Rim = [&](int32 k) { return C + FVector(FMath::Cos(k * UE_PI / 4), FMath::Sin(k * UE_PI / 4), 0) * Half; };
			Out.Top.Quad(Rim(0), Rim(1), Rim(2), Rim(3), Up);
			Out.Top.Quad(Rim(0), Rim(3), Rim(4), Rim(7), Up);
			Out.Top.Quad(Rim(4), Rim(5), Rim(6), Rim(7), Up);
		}

		// Markings, broken into short pieces so they stop at junctions.
		Path Line;
		Line.set(L);
		const auto Stripe = [&](double At, double Width, double Dash, double Gap)
		{
			for (double S = 5; S + Dash < Line.length() - 5; S += Dash + Gap)
			{
				const double H0 = Line.heading(S), H1 = Line.heading(S + Dash);
				const FVector P0 = ToM(Line.at(S)), P1 = ToM(Line.at(S + Dash)), N0(-FMath::Sin(H0), FMath::Cos(H0), 0), N1(-FMath::Sin(H1), FMath::Cos(H1), 0), Z(0, 0, Lift + 0.012);
				Out.Lines.Quad(P0 + N0 * (At - Width / 2) + Z, P1 + N1 * (At - Width / 2) + Z, P1 + N1 * (At + Width / 2) + Z, P0 + N0 * (At + Width / 2) + Z, Up);
			}
		};
		if (W.cls < 8) { Stripe(-Half + 0.3, 0.15, 8, 0); Stripe(Half - 0.3, 0.15, 8, 0); }
		if (!W.oneway && W.cls <= 10) { Stripe(0, 0.12, 3, 5); }
		for (int32 k = 1; W.oneway && k < W.lanes; ++k) { Stripe(-Half + W.width * k / W.lanes, 0.12, 3, 7); }

		// Concrete barriers on the expressway and on every raised road, left open where another road joins.
		for (const double K : {-1.0, 1.0})
		{
			const TArray<FVector> In0 = OffsetLine(L, K * (Half + 0.15), 0), Out0 = OffsetLine(L, K * (Half + 0.55), 0);
			for (int32 i = 0; i + 1 < In0.Num(); ++i)
			{
				const bool bRaised = L[i].z > 0.5 || L[i + 1].z > 0.5;
				if (W.cls != 0 && !bRaised) { continue; }
				const double Length = FVector::Dist2D(In0[i], In0[i + 1]);
				const int32 Pieces = FMath::Max(1, FMath::RoundToInt(Length / 6));
				for (int32 p = 0; p < Pieces; ++p)
				{
					const double T0 = static_cast<double>(p) / Pieces, T1 = static_cast<double>(p + 1) / Pieces;
					const FVector I0 = FMath::Lerp(In0[i], In0[i + 1], T0), I1 = FMath::Lerp(In0[i], In0[i + 1], T1), O0 = FMath::Lerp(Out0[i], Out0[i + 1], T0), O1 = FMath::Lerp(Out0[i], Out0[i + 1], T1);
					if (!Free((I0 + O1) / 2, 0.05)) { continue; }
					const FVector H(0, 0, 0.9), Side = (O0 - I0).GetSafeNormal(), Fwd = (I1 - I0).GetSafeNormal();
					Out.Walls.Quad(I0, I1, I1 + H, I0 + H, -Side);
					Out.Walls.Quad(O0, O1, O1 + H, O0 + H, Side);
					Out.Walls.Quad(I0 + H, I1 + H, O1 + H, O0 + H, Up);
					Out.Walls.Quad(I0, O0, O0 + H, I0 + H, -Fwd);
					Out.Walls.Quad(I1, O1, O1 + H, I1 + H, Fwd);
				}
			}
		}

		// Decks and embankments
		const TArray<FVector> DA = OffsetLine(L, -Half - 0.6, -0.01), DB = OffsetLine(L, Half + 0.6, -0.01);
		for (int32 i = 0; i + 1 < DA.Num(); ++i)
		{
			if (L[i].z < 0.15 && L[i + 1].z < 0.15) { continue; }
			// Low ramps are solid down to the ground, high parts are a one metre deck.
			const auto Depth = [&W](double Z) { return FVector(0, 0, -(W.bridge || Z > 3.5 ? 1.0 : Z + 0.3)); };
			const FVector D0 = Depth(L[i].z), D1 = Depth(L[i + 1].z), Side = (DB[i] - DA[i]).GetSafeNormal();
			Out.Walls.Quad(DA[i] + D0, DA[i + 1] + D1, DB[i + 1] + D1, DB[i] + D0, -Up);
			Out.Walls.Quad(DA[i], DA[i + 1], DA[i + 1] + D1, DA[i] + D0, -Side);
			Out.Walls.Quad(DB[i], DB[i + 1], DB[i + 1] + D1, DB[i] + D0, Side);
		}
		for (double S = 8; S < Line.length() - 8; S += 22)
		{
			const Vec3 C = Line.at(S);
			if (C.z > 3.4 && City.nearest({C.x, C.y, 0}).off > 1.6)
			{
				Pillars->AddInstance(FTransform(FQuat::Identity, FVector(C.x, C.y, C.z / 2 - 0.6) * 100, FVector(1.3, 1.3, C.z - 0.9)), true);
			}
		}

		// Street lamps
		for (double S = 14; W.cls <= 10 && S < Line.length() - 6; S += 38)
		{
			const double H = Line.heading(S);
			const FVector Right(-FMath::Sin(H), FMath::Cos(H), 0), C = ToM(Line.at(S)), Foot = C + Right * (Half + 0.9);
			if (!Free(Foot, 0.6) || InPlot(Foot, 1)) { continue; }
			Posts->AddInstance(FTransform(FQuat::Identity, (Foot + FVector(0, 0, 3.6)) * 100, FVector(0.14, 0.14, 7.2)), true);
			const FVector Head = Foot - Right * 1.3 + FVector(0, 0, 7.1);
			AddCube(Lamps, Head, FVector(0.28, 1.3, 0.10), H);
			LampPoints.Add(Head - FVector(0, 0, 0.3));
		}
	}
	for (auto& E : Chunks)
	{
		E.second.Top.Commit(NewMesh(true, TEXT("Asphalt")), 0, Asphalt, true);
		if (E.second.Lines.V.Num() > 0) { E.second.Lines.Commit(NewMesh(false, TEXT("Paint")), 0, Paint); }
		if (E.second.Walls.V.Num() > 0) { E.second.Walls.Commit(NewMesh(true, TEXT("Concrete")), 0, Concrete, true); }
	}
}

void ADroubWorldActor::BuildBlocks(const AlgiersCity& City)
{
	// Mapped outlines; heights, colours and windows are invented.
	const FLinearColor Colors[] = {FLinearColor(0.78f, 0.74f, 0.66f), FLinearColor(0.72f, 0.64f, 0.52f), FLinearColor(0.84f, 0.82f, 0.77f), FLinearColor(0.55f, 0.27f, 0.18f), FLinearColor(0.70f, 0.68f, 0.62f)};
	WindowMat = DroubMat::Make(this, TEXT("Emissive"), FLinearColor(0.05f, 0.06f, 0.08f));
	UHierarchicalInstancedStaticMeshComponent* Lit = Instances(CubeMesh, WindowMat, false, false);
	UHierarchicalInstancedStaticMeshComponent* Unlit = Instances(CubeMesh, DroubMat::Make(this, TEXT("Glass"), FLinearColor(0.03f, 0.035f, 0.045f)), false, false);
	UHierarchicalInstancedStaticMeshComponent* Frames = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.85f, 0.83f, 0.78f)), false);
	UHierarchicalInstancedStaticMeshComponent* Shutters = Instances(CubeMesh, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.08f, 0.22f, 0.32f)), false);
	UHierarchicalInstancedStaticMeshComponent* Tanks = Instances(CylinderMesh, DroubMat::Make(this, TEXT("Plastic"), FLinearColor(0.10f, 0.22f, 0.45f)), false);
	std::map<std::pair<int32, int32>, std::vector<FFlatMesh>> Chunks;
	const FVector Up(0, 0, 1);
	for (const algiers::Block& B : algiers::kBlocks)
	{
		FRandomStream Rng(static_cast<int32>(B.osm % 1000003));
		std::vector<Vec3> O;
		for (int32 i = 0; i < B.count; ++i) { O.push_back({algiers::kCorners[B.first + i].x / 100.0, algiers::kCorners[B.first + i].y / 100.0, 0}); }
		std::vector<FFlatMesh>& Set = Chunks[{static_cast<int32>(std::floor(O[0].x / 600)), static_cast<int32>(std::floor(O[0].y / 600))}];
		Set.resize(5);
		FFlatMesh& M = Set[Rng.RandRange(0, 4)];
		const double H = B.levels * 3.1 + 0.9;                // includes a roof parapet
		const FVector High(0, 0, H), Deep(0, 0, -0.3);
		for (int32 i = 0; i < B.count; ++i)
		{
			// Outlines turn clockwise on screen (y points south), so the outside is on the right of (dy, -dx).
			const FVector P = ToM(O[i]), Q = ToM(O[(i + 1) % B.count]), Dir = (Q - P).GetSafeNormal2D(), Outside(Dir.Y, -Dir.X, 0);
			M.Quad(P + Deep, Q + Deep, Q + High, P + High, Outside);
			M.Quad(P + High - FVector(0, 0, 0.9), Q + High - FVector(0, 0, 0.9), Q + High, P + High, -Outside);  // inside of the parapet
			const double Length = FVector::Dist2D(P, Q), Yaw = FMath::Atan2(Dir.Y, Dir.X);
			if (Length < 3.4) { continue; }
			const int32 Count = FMath::Min(14, FMath::RoundToInt(Length / 3.3));
			for (int32 f = 0; f < B.levels; ++f)
			{
				for (int32 k = 0; k < Count; ++k)
				{
					const FVector At = P + Dir * (Length * (k + 0.5) / Count) + FVector(0, 0, f * 3.1 + 1.7);
					if (f == 0) { AddCube(Shutters, At + Outside * 0.03 - FVector(0, 0, 0.35), FVector(FMath::Min(2.3, Length / Count - 0.5), 0.10, 2.4), Yaw); continue; }
					AddCube(Rng.FRand() < 0.4f ? Lit : Unlit, At, FVector(1.1, 0.08, 1.3), Yaw);
					AddCube(Frames, At + Outside * 0.08 - FVector(0, 0, 0.72), FVector(1.4, 0.22, 0.09), Yaw);
					if ((k + f) % 5 == 0) { AddCube(Frames, At + Outside * 0.5 - FVector(0, 0, 1.55), FVector(2.2, 1.0, 0.12), Yaw); AddCube(Shutters, At + Outside * 0.97 - FVector(0, 0, 1.05), FVector(2.2, 0.05, 0.9), Yaw); }
				}
			}
		}
		const std::vector<int> T = triangulate(O);
		for (size_t i = 0; i + 2 < T.size(); i += 3)
		{
			const FVector R(0, 0, H - 0.9), P = ToM(O[T[i]]) + R, Q = ToM(O[T[i + 1]]) + R, S = ToM(O[T[i + 2]]) + R;
			M.Tri(P, Q, S, Up);
		}
		if (T.size() > 2 && Rng.FRand() < 0.6f)
		{
			const FVector C = (ToM(O[T[0]]) + ToM(O[T[1]]) + ToM(O[T[2]])) / 3;
			Tanks->AddInstance(FTransform(FQuat::Identity, (C + FVector(0, 0, H - 0.2)) * 100, FVector(1.1, 1.1, 1.3)), true);
		}
	}
	TArray<UMaterialInstanceDynamic*> Mats;
	for (const FLinearColor& C : Colors) { Mats.Add(DroubMat::Make(this, TEXT("Plaster"), C)); }
	for (auto& E : Chunks)
	{
		for (int32 i = 0; i < 5; ++i) { if (E.second[i].V.Num() > 0) { E.second[i].Commit(NewMesh(true, TEXT("Wall")), 0, Mats[i], true); } }
	}
}

void ADroubWorldActor::BuildSeafront(const AlgiersCity& City)
{
	UMaterialInstanceDynamic* Paving = DroubMat::Make(this, TEXT("Concrete"), FLinearColor(0.52f, 0.47f, 0.40f));
	WetMats.Add(Paving);
	UHierarchicalInstancedStaticMeshComponent* Trunks = Instances(CylinderMesh, DroubMat::Make(this, TEXT("Bark"), FLinearColor(0.16f, 0.11f, 0.07f)), true);
	UHierarchicalInstancedStaticMeshComponent* Leaves = Instances(SphereMesh, DroubMat::Make(this, TEXT("Leaves"), FLinearColor(0.06f, 0.13f, 0.04f)), false);
	FFlatMesh Walk;
	FRandomStream Rng(16);
	int32 Trees = 0;
	for (const algiers::Way& W : algiers::kFoot)
	{
		const std::vector<Vec3> L = WayLine(W, algiers::kFootNodes);
		const TArray<FVector> A = OffsetLine(L, -W.width / 2, 0.006), B = OffsetLine(L, W.width / 2, 0.006);
		for (int32 i = 0; i + 1 < A.Num(); ++i) { Walk.Quad(A[i], A[i + 1], B[i + 1], B[i], FVector(0, 0, 1)); }
		// Palms: a tapered trunk and drooping three-dimensional fronds.
		Path Line;
		Line.set(L);
		for (double S = 9; S < Line.length() && Trees < 1600; S += 17)
		{
			const double H = Line.heading(S);
			const FVector P = ToM(Line.at(S)) + FVector(-FMath::Sin(H), FMath::Cos(H), 0) * (W.width / 2 + 1.6);
			if (P.Z > 0.3 || City.ground({P.X, P.Y, 0}) != 1 || City.nearest({P.X, P.Y, 0}).off < 1.5 || Rng.FRand() < 0.35f) { continue; }
			++Trees;
			const double Tall = Rng.FRandRange(4.5, 7.5);
			for (int32 k = 0; k < 4; ++k)
			{
				const double R = 0.34 - 0.05 * k;
				Trunks->AddInstance(FTransform(FQuat::Identity, (P + FVector(0, 0, Tall * (k + 0.5) / 4)) * 100, FVector(R, R, Tall / 4 + 0.05)), true);
			}
			for (int32 k = 0; k < 11; ++k)
			{
				const double Yaw = k * UE_TWO_PI / 11 + Rng.FRandRange(-0.15, 0.15), Droop = k % 2 ? 0.55 : 0.15;
				const FQuat Q = FQuat(FVector::UpVector, Yaw) * FQuat(FVector::RightVector, Droop);
				Leaves->AddInstance(FTransform(Q, (P + FVector(0, 0, Tall)) * 100 + Q.RotateVector(FVector(110, 0, 0)), FVector(2.4, 0.42, 0.10)), true);
			}
		}
	}
	Walk.Commit(NewMesh(true, TEXT("Asphalt")), 0, Paving, true);

	const algiers::Place &Park = AlgiersCity::place("parking"), &Sea = AlgiersCity::place("waterfront");
	const Vec3 P = AlgiersCity::node(Park.node), S = AlgiersCity::node(Sea.node);
	AddSign(ToM(P) + FVector(0, 0, 5.5), 90, TEXT("باركينغ الصابلات"), TEXT("PARKING LES SABLETTES"), FLinearColor(0.01f, 0.08f, 0.32f));
	AddSign(ToM(S) + FVector(0, 0, 3.6), 90, TEXT("كورنيش الصابلات"), TEXT("PROMENADE DES SABLETTES"), FLinearColor(0.02f, 0.22f, 0.24f));
}

void ADroubWorldActor::BuildGarage(const algiers::Place& P)
{
	GaragePlace = P;
	UMaterialInstanceDynamic* Concrete = DroubMat::Make(this, TEXT("Concrete"), FLinearColor(0.34f, 0.33f, 0.31f));
	UHierarchicalInstancedStaticMeshComponent* Slab = Instances(CubeMesh, Concrete, true);
	UHierarchicalInstancedStaticMeshComponent* Wall = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.70f, 0.60f, 0.46f)), true);
	UHierarchicalInstancedStaticMeshComponent* Wood = Instances(CubeMesh, DroubMat::Make(this, TEXT("Bark"), FLinearColor(0.25f, 0.15f, 0.08f)), true);
	UHierarchicalInstancedStaticMeshComponent* Steel = Instances(CubeMesh, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.45f, 0.10f, 0.06f)), true);
	const double D = P.deep / 2, W = P.wide / 2;
	Put(Slab, P, P.back / 2, 0, -0.09, FVector(P.deep + P.back, P.wide, 0.2));
	Put(Wall, P, -D + 0.15, 0, 2, FVector(0.3, P.wide, 4));
	for (const double K : {-1.0, 1.0}) { Put(Wall, P, 0, K * (W - 0.15), 2, FVector(P.deep, 0.3, 4)); Put(Wall, P, D - 0.15, K * (W - 0.8), 2, FVector(0.3, 1.3, 4)); }
	Put(Wall, P, 0, 0, 4.15, FVector(P.deep + 0.4, P.wide + 0.4, 0.3));
	Put(Wall, P, D - 0.15, 0, 3.6, FVector(0.3, P.wide, 0.8));
	// Tool bench along the back wall
	Put(Wood, P, -D + 0.75, 0, 0.88, FVector(0.75, 4.2, 0.08));
	for (const double K : {-1.9, 1.9}) { Put(Wood, P, -D + 0.75, K, 0.42, FVector(0.6, 0.1, 0.84)); }
	Put(Steel, P, -D + 0.7, -1.2, 1.05, FVector(0.4, 0.7, 0.28));
	Put(Steel, P, -D + 0.42, 1.0, 1.7, FVector(0.08, 1.8, 0.9));
	Shutter = MovingBox(FLinearColor(0.10f, 0.26f, 0.42f), false);
	SetShutter(0);
	const Vec3 Bulb = AlgiersCity::at(P, -1.5);
	AddBulb(FVector(Bulb.x, Bulb.y, 3.7), 18.f, 11.f);
	const Vec3 Sign = AlgiersCity::at(P, D + 0.1);
	AddSign(FVector(Sign.x, Sign.y, 4.9), Degrees(P.yaw), UTF8_TO_TCHAR(P.ar), TEXT("GARAGE"), FLinearColor(0.35f, 0.05f, 0.03f));
	const Vec3 Riad = AlgiersCity::at(P, -D + 2.0, -3.2);
	AddPerson(FVector(Riad.x, Riad.y, 0), P.yaw, FLinearColor(0.05f, 0.12f, 0.30f), FLinearColor(0.05f, 0.12f, 0.28f));
}

void ADroubWorldActor::BuildBakery(const algiers::Place& P)
{
	BakeryPlace = P;
	UHierarchicalInstancedStaticMeshComponent* Floor = Instances(CubeMesh, DroubMat::Make(this, TEXT("Concrete"), FLinearColor(0.60f, 0.55f, 0.46f)), true);
	UHierarchicalInstancedStaticMeshComponent* Wall = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.86f, 0.78f, 0.62f)), true);
	UHierarchicalInstancedStaticMeshComponent* Wood = Instances(CubeMesh, DroubMat::Make(this, TEXT("Bark"), FLinearColor(0.30f, 0.17f, 0.08f)), true);
	UHierarchicalInstancedStaticMeshComponent* Glass = Instances(CubeMesh, DroubMat::Make(this, TEXT("Glass"), FLinearColor(0.10f, 0.13f, 0.14f)), true);
	UHierarchicalInstancedStaticMeshComponent* Bread = Instances(SphereMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.62f, 0.34f, 0.12f)), false);
	const double D = P.deep / 2, W = P.wide / 2;
	Put(Floor, P, P.back / 2, 0, -0.09, FVector(P.deep + P.back, P.wide, 0.2));
	Put(Wall, P, -D + 0.15, 0, 1.8, FVector(0.3, P.wide, 3.6));
	for (const double K : {-1.0, 1.0}) { Put(Wall, P, 0, K * (W - 0.15), 1.8, FVector(P.deep, 0.3, 3.6)); }
	Put(Wall, P, 0, 0, 3.75, FVector(P.deep + 0.5, P.wide + 0.5, 0.3));
	// Street front: a 1.6 m doorway in the middle, a shop window on each side.
	for (const double K : {-1.0, 1.0})
	{
		const double Mid = K * (0.8 + W) / 2, Wide = W - 0.8;
		Put(Wall, P, D - 0.15, Mid, 0.4, FVector(0.3, Wide, 0.8));
		Put(Glass, P, D - 0.15, Mid, 1.65, FVector(0.06, Wide - 0.2, 1.7));
		Put(Wall, P, D - 0.15, K * 0.88, 1.25, FVector(0.3, 0.16, 2.5));
	}
	Put(Wall, P, D - 0.15, 0, 3.05, FVector(0.3, P.wide, 1.1));
	// Counter with a gap on the right for the baker, shelves behind it
	Put(Wood, P, -1.2, -0.6, 0.52, FVector(0.7, P.wide - 2.4, 1.04));
	for (int32 Row = 0; Row < 3; ++Row)
	{
		Put(Wood, P, -D + 0.55, 0, 0.9 + Row * 0.65, FVector(0.5, P.wide - 1.2, 0.05));
		for (int32 k = 0; k < 16; ++k)
		{
			const Vec3 At = AlgiersCity::at(P, -D + 0.55, -W + 1.0 + k * (P.wide - 2.0) / 15);
			const FVector Size = Row == 1 ? FVector(0.24, 0.24, 0.09) : FVector(0.45, 0.10, 0.09);
			Bread->AddInstance(FTransform(FQuat(FVector::UpVector, P.yaw), FVector(At.x, At.y, 0.98 + Row * 0.65) * 100, Size), true);
		}
	}
	const Vec3 Zohra = AlgiersCity::at(P, -2.4, -0.4), Client = AlgiersCity::at(P, 0.6, 2.9);
	AddPerson(FVector(Zohra.x, Zohra.y, 0.01), P.yaw, FLinearColor(0.75f, 0.72f, 0.68f), FLinearColor(0.20f, 0.08f, 0.14f));
	AddPerson(FVector(Client.x, Client.y, 0.01), P.yaw + UE_PI, FLinearColor(0.10f, 0.22f, 0.14f), FLinearColor(0.04f, 0.05f, 0.09f));
	const Vec3 Lamp = AlgiersCity::at(P, -0.5), Sign = AlgiersCity::at(P, D + 0.12), Prices = AlgiersCity::at(P, -D + 0.34);
	AddBulb(FVector(Lamp.x, Lamp.y, 3.3), 16.f, 9.f);
	AddSign(FVector(Sign.x, Sign.y, 4.3), Degrees(P.yaw), UTF8_TO_TCHAR(P.ar), TEXT("BOULANGERIE"), FLinearColor(0.42f, 0.20f, 0.03f));
	AddSign(FVector(Prices.x, Prices.y, 2.95), Degrees(P.yaw), TEXT("خبز 15  •  مطلوع 40"), TEXT("DZD"), FLinearColor(0.05f, 0.07f, 0.06f));
	BakeryDoor = MovingBox(FLinearColor(0.30f, 0.17f, 0.08f), true);
	SetBakeryDoor(0);
}

void ADroubWorldActor::BuildFamilyHouse(const algiers::Place& P)
{
	// A lived-in front with real depth; its rooms are not built yet, so the door does not pretend to open.
	UHierarchicalInstancedStaticMeshComponent* Wall = Instances(CubeMesh, DroubMat::Make(this, TEXT("Plaster"), FLinearColor(0.82f, 0.78f, 0.70f)), true);
	UHierarchicalInstancedStaticMeshComponent* Door = Instances(CubeMesh, DroubMat::Make(this, TEXT("Metal"), FLinearColor(0.05f, 0.25f, 0.22f)), true);
	UHierarchicalInstancedStaticMeshComponent* Pane = Instances(CubeMesh, WindowMat, false, false);
	const double D = P.deep / 2;
	Put(Wall, P, P.back / 2, 0, -0.09, FVector(P.deep + P.back, P.wide, 0.2));
	Put(Wall, P, -0.5, 0, 3.3, FVector(P.deep - 1, P.wide, 6.6));
	Put(Door, P, D - 0.97, 0, 1.15, FVector(0.12, 1.2, 2.3));
	Put(Wall, P, D - 0.4, 0, 0.08, FVector(1.2, 2.0, 0.16));
	for (const double K : {-3.0, 3.0}) { for (const double Z : {1.7, 4.9}) { Put(Pane, P, D - 0.98, K, Z, FVector(0.08, 1.3, 1.3)); } }
	Put(Wall, P, D - 0.5, 0, 3.4, FVector(1.1, 4.0, 0.14));
	Put(Door, P, D, 0, 3.95, FVector(0.05, 4.0, 0.95));
	const Vec3 Sign = AlgiersCity::at(P, D - 0.85);
	AddSign(FVector(Sign.x, Sign.y, 2.85), Degrees(P.yaw), UTF8_TO_TCHAR(P.ar), TEXT("16"), FLinearColor(0.02f, 0.10f, 0.20f));
}

void ADroubWorldActor::Build(const AlgiersCity& City)
{
	BuildGround();
	BuildRoads(City);
	BuildBlocks(City);
	BuildSeafront(City);
	BuildGarage(AlgiersCity::place("garage"));
	BuildBakery(AlgiersCity::place("bakery"));
	BuildFamilyHouse(AlgiersCity::place("family"));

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
	const float H = FMath::Max(0.05f, 3.2f * (1.f - Open));
	const Vec3 At = AlgiersCity::at(GaragePlace, GaragePlace.deep / 2 - 0.35);
	Shutter->SetRelativeLocationAndRotation(FVector(At.x, At.y, 3.2 - H / 2) * 100.0, FRotator(0, Degrees(GaragePlace.yaw), 0));
	Shutter->SetRelativeScale3D(FVector(0.08, GaragePlace.wide - 2.8, H));
}

void ADroubWorldActor::SetBakeryDoor(float Open)
{
	if (!BakeryDoor) { return; }
	// The leaf turns inwards around its left edge. Closing time never locks anybody in: the caller opens it from the inside.
	const double Turn = FMath::Clamp(static_cast<double>(Open), 0.0, 1.0) * 1.5;
	const double Cos = FMath::Cos(Turn), Sin = FMath::Sin(Turn);
	const Vec3 At = AlgiersCity::at(BakeryPlace, BakeryPlace.deep / 2 - 0.15 - 0.8 * Sin, -0.8 + 0.8 * Cos);
	BakeryDoor->SetRelativeLocationAndRotation(FVector(At.x, At.y, 1.25) * 100.0, FRotator(0, Degrees(BakeryPlace.yaw + Turn), 0));
	BakeryDoor->SetRelativeScale3D(FVector(0.06, 1.58, 2.48));
	const bool bSolid = Open < 0.6f;
	if (bSolid != bDoorSolid)
	{
		bDoorSolid = bSolid;
		BakeryDoor->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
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

	const bool bRain = Weather.rain > 0.08;
	Rain->SetVisibility(bRain);
	if (bRain)
	{
		RainFall = FMath::Fmod(RainFall + Dt * 1100.f, 900.f);
		Rain->SetWorldLocation(Viewer + FVector(0, 0, -250 - RainFall));
	}
}

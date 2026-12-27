#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DroubRules.h"
#include "DroubWorldActor.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;

/** Builds the first Bouira district, its sky and its weather from droub::FirstDistrict. */
UCLASS()
class DROUB_API ADroubWorldActor : public AActor
{
	GENERATED_BODY()
public:
	ADroubWorldActor();
	void Build(const droub::FirstDistrict& District);
	void UpdateSky(float Dt, const droub::WorldClock& Clock, const droub::Weather& Weather, const FVector& Viewer);
	void SetShutter(float Open);
	bool IsInTunnel(const FVector& P) const;
	/** Set by the graphics presets: 0 low, 1 balanced, 2 maximum. */
	void SetDetail(int32 Level);

private:
	UHierarchicalInstancedStaticMeshComponent* Instances(UStaticMesh* Mesh, UMaterialInstanceDynamic* Mat, bool bCollision, bool bShadow = true);
	UProceduralMeshComponent* NewMesh(bool bCollision, const TCHAR* SurfaceTag);
	void AddSign(const FVector& Metres, float YawDegrees, const FString& Arabic, const FString& Latin, const FLinearColor& Back);
	void BuildRoads(const droub::FirstDistrict& D);
	void BuildTown(const droub::FirstDistrict& D);
	void BuildGarageAndCourtyard(const droub::FirstDistrict& D);
	void BuildMountains();
	void AddCube(UHierarchicalInstancedStaticMeshComponent* To, const FVector& CenterM, const FVector& SizeM, double YawRadians = 0);

	UPROPERTY() TObjectPtr<USceneComponent> SceneRoot;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY() TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Rain;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Shutter;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampPool;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> WetMats;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WindowMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StreetLampMat;

	TArray<FVector> LampPoints;
	FVector TunnelCenter = FVector::ZeroVector;
	float LampTimer = 0, RainFall = 0, ThunderTimer = 6, Flash = 0;
	int32 Detail = -1;
};

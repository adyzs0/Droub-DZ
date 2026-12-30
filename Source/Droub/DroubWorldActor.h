#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DroubAlgiers.h"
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

/** Builds the Algiers corridor, its shops, sky and weather from droub::AlgiersCity. */
UCLASS()
class DROUB_API ADroubWorldActor : public AActor
{
	GENERATED_BODY()
public:
	ADroubWorldActor();
	void Build(const droub::AlgiersCity& City);
	void UpdateSky(float Dt, const droub::WorldClock& Clock, const droub::Weather& Weather, const FVector& Viewer);
	/** 0 closed, 1 open. */
	void SetShutter(float Open);
	void SetBakeryDoor(float Open);
	/** Set by the graphics presets: 0 low, 1 balanced, 2 maximum. */
	void SetDetail(int32 Level);

private:
	UHierarchicalInstancedStaticMeshComponent* Instances(UStaticMesh* Mesh, UMaterialInstanceDynamic* Mat, bool bCollision, bool bShadow = true);
	UProceduralMeshComponent* NewMesh(bool bCollision, const TCHAR* SurfaceTag);
	UStaticMeshComponent* MovingBox(const FLinearColor& Color, bool bCollision);
	void AddSign(const FVector& Metres, float YawDegrees, const FString& Arabic, const FString& Latin, const FLinearColor& Back);
	void AddBulb(const FVector& Metres, float Candela, float RadiusM);
	void AddPerson(const FVector& Feet, double Yaw, const FLinearColor& Top, const FLinearColor& Trousers);
	void BuildGround();
	void BuildRoads(const droub::AlgiersCity& C);
	void BuildBlocks(const droub::AlgiersCity& C);
	void BuildSeafront(const droub::AlgiersCity& C);
	void BuildGarage(const droub::algiers::Place& P);
	void BuildBakery(const droub::algiers::Place& P);
	void BuildFamilyHouse(const droub::algiers::Place& P);
	void AddCube(UHierarchicalInstancedStaticMeshComponent* To, const FVector& CenterM, const FVector& SizeM, double YawRadians = 0);
	/** Box inside a plot: metres towards the street, metres to the right when facing it, height of its centre. */
	void Put(UHierarchicalInstancedStaticMeshComponent* To, const droub::algiers::Place& P, double Ahead, double Side, double Z, const FVector& SizeM);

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
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BakeryDoor;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampPool;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> WetMats;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WindowMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StreetLampMat;

	TArray<FVector> LampPoints;
	droub::algiers::Place GaragePlace{}, BakeryPlace{};
	bool bDoorSolid = true;
	float LampTimer = 0, RainFall = 0, ThunderTimer = 6, Flash = 0;
	int32 Detail = -1;
};

#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "DroubRules.h"
#include "DroubCar.generated.h"

class UBoxComponent;
class UCameraComponent;
class UDroubEngineAudio;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;

UENUM()
enum class EDroubLights : uint8 { Off, Low, High, Auto };
UENUM()
enum class EDroubCamera : uint8 { Chase, Hood, Bumper, Cockpit };

/** Draws one droub::VehicleSim and gives it ground contact and collisions. */
UCLASS()
class DROUB_API ADroubCar : public APawn
{
	GENERATED_BODY()
public:
	ADroubCar();

	void Setup(const droub::VehicleSpec& Spec, const FLinearColor& Paint, bool bPlayerCar);
	void PlaceOnGround(const droub::Vec3& Ground, double Yaw);
	void StepCar(float Dt, const droub::Inputs& In, double Wetness);
	/** Refreshes lamps, wheels, sound and the camera. */
	void UpdateVisuals(float Dt, bool bDark, bool bHighBeamHeld, bool bInTunnel);
	void CycleLights();
	void CycleCamera();
	bool AreHeadlightsOn(bool bDark) const { return Lights == EDroubLights::Low || Lights == EDroubLights::High || (Lights == EDroubLights::Auto && bDark); }

	TUniquePtr<droub::VehicleSim> Sim;
	EDroubLights Lights = EDroubLights::Auto;
	EDroubCamera CameraMode = EDroubCamera::Chase;

private:
	void BuildBody(const droub::VehicleSpec& Spec, const FLinearColor& Paint);
	UStaticMeshComponent* AddBox(const FVector& Center, const FVector& Size, UMaterialInstanceDynamic* Mat);
	void SampleGround(droub::GroundSample (&Out)[4]) const;

	UPROPERTY() TObjectPtr<UBoxComponent> Box;
	UPROPERTY() TObjectPtr<USceneComponent> Shell;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Body;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UDroubEngineAudio> Audio;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Headlights;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BrakeMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LampMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ReverseMat;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;

	bool bPlayer = false;
	double WheelSpin = 0;
	FVector CameraPos = FVector::ZeroVector;
	bool bCameraReady = false;
	double BodyLength = 4;
	double RoofZ = 1;
};

#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DroubWalker.generated.h"

class UCameraComponent;
class UStaticMeshComponent;

/** The player on foot. The figure is assembled from simple parts until real character art exists. */
UCLASS()
class DROUB_API ADroubWalker : public ACharacter
{
	GENERATED_BODY()
public:
	ADroubWalker();
	/** Move: x forward, y right, each -1..1, relative to the view. */
	void Walk(const FVector2D& Move, bool bSprint, bool bSlow, float Dt);
	void Look(float YawDelta, float PitchDelta);
	void FaceTo(double YawDegrees);
	void SetFirstPerson(bool bOn);
	bool IsFirstPerson() const { return bFirst; }
	void SetCarrying(bool bOn);
	/** Limbs and camera, every frame. */
	void UpdateFigure(float Dt);
	FVector Feet() const;
	FVector Eyes() const;
	double ViewYaw() const { return Yaw; }
	FVector ViewDirection() const;
	float CameraDistance = 320.f;

private:
	UStaticMeshComponent* Part(const TCHAR* Name, USceneComponent* To, UStaticMesh* Mesh, const FVector& AtCm, const FVector& Size);
	void Paint(UStaticMeshComponent* C, const FLinearColor& Color);

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> Figure;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hair;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bag;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Joints;   // left arm, right arm, left leg, right leg
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Limbs;

	double Yaw = 0, Pitch = -8, Stride = 0;
	float Reach = 320.f;
	bool bFirst = false, bCarry = false;
};

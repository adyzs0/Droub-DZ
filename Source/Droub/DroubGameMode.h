#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DroubAlgiers.h"
#include "DroubGraphics.h"
#include "DroubLife.h"
#include "DroubGameMode.generated.h"

class ADroubCar;
class ADroubWalker;
class ADroubWorldActor;
class SDroubHud;

UENUM()
enum class EDroubPanel : uint8 { None, Warning, Main, Settings, Store, StoreItem, Map, Bakery, Garage };
UENUM()
enum class EDroubTarget : uint8 { None, Baker, FamilyDoor, Boot, Workshop, Car };

/** Owns the city, the player on foot or at the wheel, the clock, the work and the save. */
UCLASS()
class DROUB_API ADroubGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ADroubGameMode();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Dt) override;

	// Read by the HUD
	TUniquePtr<droub::AlgiersCity> City;
	droub::CityGps Gps;
	droub::WorldClock Clock;
	droub::Weather Weather;
	droub::Profile Profile;
	FDroubGraphics Graphics;
	UPROPERTY() TObjectPtr<ADroubCar> Player;
	UPROPERTY() TObjectPtr<ADroubWalker> Walker;     // set only while on foot
	EDroubPanel Panel = EDroubPanel::None;
	EDroubTarget Target = EDroubTarget::None;
	bool bArabic = true, bZqsd = false, bShowFps = true, bInvertLook = false;
	int32 FpsCorner = 0;                             // 0 left, 1 centre, 2 right
	float LookSpeed = 1.f, Fps = 0, FrameMs = 0;
	FString Toast, StoreTitle;
	float ToastTime = 0;
	int32 Basket[4] = {0, 0, 0, 0};
	int32 ShownCar = 2;

	FString T(const TCHAR* Arabic, const TCHAR* English) const { return bArabic ? Arabic : English; }
	void Say(const FString& Text, float Seconds = 3.5f) { Toast = Text; ToastTime = Seconds; }
	bool OnFoot() const { return Walker != nullptr; }
	bool Story() const { return Profile.mode == "story"; }
	void Open(EDroubPanel P);
	void Resume();
	void AcceptWarning();
	void PlayMode(bool bStory);
	void TakeWork();
	void GuideTo(const char* PlaceId);
	void AdvanceTime(double Minutes);
	void NextWeather();
	int32 BasketTotal() const;
	void ChangeBasket(int32 Index, int32 By);
	void PayBasket();
	void BuyShownCar();
	void SellShownCar();
	void DriveShownCar();
	FString Objective() const;
	FString Prompt() const;
	droub::Vec3 PlayerPos() const;
	double PlayerYaw() const;

private:
	void SpawnCar(const droub::Vec3& Ground, double Yaw);
	void SpawnWalker(const FVector& Ground, double YawDegrees);
	void ReadKeys(float Dt);
	void DriveKeys(float Dt);
	void WalkKeys(float Dt);
	void LeaveCar();
	void EnterCar();
	void FindTarget();
	void Interact();
	void Recover();
	void StepWorld(float Dt);
	void GuideJob();
	void SaveGame();
	void LoadGame();
	void SmokeTest();
	FString SavePath() const;

	UPROPERTY() TObjectPtr<ADroubWorldActor> World;
	TSharedPtr<SDroubHud> Hud;
	droub::Inputs PlayerInput;
	float ShutterOpen = 0, DoorOpen = 0, SaveTimer = 0, FpsTimer = 0;
	int32 FpsFrames = 0, BasketNumber = 0;
	bool bHighBeam = false, bSmokeWalked = false;
	FString SmokeFile;
	int32 SmokeFrame = 0;
	double SmokeMoved = 0;
};

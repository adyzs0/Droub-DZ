#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DroubGraphics.h"
#include "DroubRules.h"
#include "DroubGameMode.generated.h"

class ADroubCar;
class ADroubWorldActor;
class SDroubHud;

/** Owns the world, the cars, the race, the clock and the save. */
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
	droub::FirstDistrict District;
	droub::RaceSession Race;
	droub::Gps Gps;
	droub::WorldClock Clock;
	droub::Weather Weather;
	droub::Profile Profile;
	droub::TestStore Store;
	FDroubGraphics Graphics;
	UPROPERTY() TObjectPtr<ADroubCar> Player;
	UPROPERTY() TArray<TObjectPtr<ADroubCar>> Rivals;
	bool bMenu = false, bMap = false, bArabic = true, bInZone = false, bAtGarage = false;
	FString Toast;
	float ToastTime = 0, ResultTime = 0;

	FString T(const TCHAR* Arabic, const TCHAR* English) const { return bArabic ? Arabic : English; }
	void SetMenu(bool bOpen);
	void SetGpsTo(int32 Node);
	void AdvanceTime(double Minutes);
	void NextWeather();
	void SelectStarter(int32 Index);
	void Say(const FString& Text, float Seconds = 3.5f) { Toast = Text; ToastTime = Seconds; }

private:
	void SpawnPlayer(const droub::VehicleSpec& Spec, const droub::Vec3& Ground, double Yaw);
	void ReadKeys(float Dt);
	void StartRace();
	void EndRace(bool bAborted);
	void Recover();
	void StepWorld(float Dt);
	void SaveGame();
	void LoadGame();
	FString SavePath() const;
	std::function<bool(int)> Open() const { const droub::Ownership O = Store.owned; return [O](int C) { return O.wilayaOpen(C); }; }

	UPROPERTY() TObjectPtr<ADroubWorldActor> World;
	TSharedPtr<SDroubHud> Hud;
	droub::Inputs PlayerInput;
	std::vector<droub::AiDriver> Drivers;
	std::vector<droub::Vec3> RacePositions;
	float ShutterOpen = 0, SaveTimer = 0;
	bool bHighBeam = false;
};

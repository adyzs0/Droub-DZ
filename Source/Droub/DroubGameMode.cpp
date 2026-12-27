#include "DroubGameMode.h"
#include "DroubCar.h"
#include "DroubHud.h"
#include "DroubWorldActor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace droub;

ADroubGameMode::ADroubGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
}

void ADroubGameMode::BeginPlay()
{
	Super::BeginPlay();
	World = GetWorld()->SpawnActor<ADroubWorldActor>();
	World->Build(District);
	LoadGame();
	const Vec3 Start = Profile.hasPosition ? Profile.pos : Vec3{-6.5, 0, 0};
	SpawnPlayer(Profile.usableCar(Store.owned), Start, Profile.hasPosition ? Profile.yaw : 0);
	if (Profile.engineOn) { Player->Sim->toggleIgnition(); }
	SetGpsTo(District.courtyardNode);
	Graphics.Load();
	Hud = SNew(SDroubHud, this);
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Hud.ToSharedRef(), 10);
	SetMenu(Graphics.NeedsFirstChoice());
}

void ADroubGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveGame();
	if (Hud && GetWorld()->GetGameViewport()) { GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Hud.ToSharedRef()); }
	Hud.Reset();
	Super::EndPlay(Reason);
}

void ADroubGameMode::SpawnPlayer(const VehicleSpec& Spec, const Vec3& Ground, double Yaw)
{
	if (Player) { Player->Destroy(); }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Player = GetWorld()->SpawnActor<ADroubCar>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	// Dark blue-black paint, like the reference picture.
	Player->Setup(Spec, FLinearColor(0.006f, 0.010f, 0.022f), true);
	Player->PlaceOnGround(Ground, Yaw);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->Possess(Player); }
}

void ADroubGameMode::SelectStarter(int32 Index)
{
	if (!bAtGarage || Race.roadClosed()) { return; }
	const VehicleSpec& V = kVehicles[FMath::Clamp(Index, 0, 2)];
	Profile.car = V.code;
	SpawnPlayer(V, {-6.5, 0, 0}, 0);
	SetGpsTo(District.courtyardNode);
	SaveGame();
}

void ADroubGameMode::SetMenu(bool bOpen)
{
	bMenu = bOpen;
	const bool bMouse = bMenu || bMap;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetShowMouseCursor(bMouse);
		if (bMouse) { PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)); }
		else { PC->SetInputMode(FInputModeGameOnly()); }
	}
}

void ADroubGameMode::SetGpsTo(int32 Node)
{
	if (!Player || !Player->Sim) { return; }
	if (!Gps.set(District.graph, Player->Sim->pos, Node, Open())) { Say(T(TEXT("ما كانش طريق مفتوح لهاد البلاصة"), TEXT("No open road leads there"))); }
}

void ADroubGameMode::AdvanceTime(double Minutes)
{
	Clock.advance(Minutes);
	Weather.settle(FMath::Max(0.0, Weather.wetness - (Weather.rain < 0.05 ? Minutes * 0.01 : 0)));
}

void ADroubGameMode::NextWeather()
{
	const int32 Count = UE_ARRAY_COUNT(kWeather);
	for (int32 i = 0; i < Count; ++i)
	{
		if (Weather.target == kWeather[i].id) { Weather.target = kWeather[(i + 1) % Count].id; return; }
	}
	Weather.target = "clear";
}

void ADroubGameMode::ReadKeys(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Player) { return; }
	const auto Hit = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	const auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	VehicleSim& Car = *Player->Sim;

	if (Hit(EKeys::Escape) || Hit(EKeys::P) || Hit(EKeys::Gamepad_Special_Right)) { bMap = false; SetMenu(!bMenu); }
	if (bMenu) { PlayerInput = Inputs(); return; }
	if (Hit(EKeys::M) || Hit(EKeys::Gamepad_Special_Left)) { bMap = !bMap; SetMenu(false); }

	const double StickX = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const double Dead = 0.15;
	double Steer = (Down(EKeys::D) || Down(EKeys::Right) ? 1 : 0) - (Down(EKeys::A) || Down(EKeys::Left) ? 1 : 0);
	if (FMath::Abs(StickX) > Dead) { Steer = FMath::Sign(StickX) * (FMath::Abs(StickX) - Dead) / (1 - Dead); }
	PlayerInput.steer = FMath::FInterpTo(PlayerInput.steer, Steer, static_cast<double>(Dt), Steer == 0 ? 10.0 : 6.0);
	PlayerInput.throttle = FMath::Max<double>(Down(EKeys::W) || Down(EKeys::Up) ? 1 : 0, PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
	PlayerInput.brake = FMath::Max<double>(Down(EKeys::S) || Down(EKeys::Down) ? 1 : 0, PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
	PlayerInput.handbrake = Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Right);
	PlayerInput.boost = Down(EKeys::LeftShift) || Down(EKeys::Gamepad_FaceButton_Bottom);

	if (Hit(EKeys::I) || Hit(EKeys::Gamepad_DPad_Up)) { Car.toggleIgnition(); }
	if (Hit(EKeys::L) || Hit(EKeys::Gamepad_DPad_Right)) { Player->CycleLights(); }
	bHighBeam = Down(EKeys::B) || Down(EKeys::Gamepad_DPad_Left);
	if (Hit(EKeys::C) || Hit(EKeys::Gamepad_RightThumbstick)) { Player->CycleCamera(); }
	if (Hit(EKeys::T))
	{
		Car.assists.automatic = !Car.assists.automatic;
		Say(Car.assists.automatic ? T(TEXT("فيتاس أوتوماتيك"), TEXT("Automatic gears")) : T(TEXT("فيتاس مانويل: Q و F"), TEXT("Manual gears: Q and F")));
	}
	if (!Car.assists.automatic && (Hit(EKeys::F) || Hit(EKeys::Gamepad_RightShoulder))) { Car.shift(1); }
	if (!Car.assists.automatic && (Hit(EKeys::Q) || Hit(EKeys::Gamepad_LeftShoulder))) { Car.shift(-1); }
	if (Hit(EKeys::R)) { Recover(); }
	if (Hit(EKeys::X) && Race.roadClosed()) { EndRace(true); }
	if (canEnterEvent(bInZone && !Race.roadClosed(), Car.speed(), Hit(EKeys::E) || Hit(EKeys::Gamepad_FaceButton_Left))) { StartRace(); }
}

void ADroubGameMode::StartRace()
{
	// The meeting point is on the grid, so everyone lines up right here.
	const Path& Line = District.sprint;
	const FLinearColor Paints[] = {FLinearColor(0.55f, 0.02f, 0.02f), FLinearColor(0.75f, 0.75f, 0.72f), FLinearColor(0.02f, 0.14f, 0.45f)};
	const int32 Cars[] = {0, 2, 1};
	RacePositions.clear();
	Drivers.assign(3, AiDriver());
	for (int32 i = 0; i < 4; ++i)
	{
		const double S = 26 - 7.0 * i, H = Line.heading(S);
		const Vec3 Spot = Line.at(S) + Vec3{-FMath::Sin(H), FMath::Cos(H), 0} * (i % 2 ? 1.9 : -1.9);
		ADroubCar* Car = Player;
		if (i > 0)
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Car = GetWorld()->SpawnActor<ADroubCar>(FVector::ZeroVector, FRotator::ZeroRotator, P);
			Car->Setup(kVehicles[Cars[i - 1]], Paints[i - 1], false);
			Car->Sim->toggleIgnition();
			Rivals.Add(Car);
			Drivers[i - 1].style = kRivals[i - 1];
			Drivers[i - 1].reset(S);
		}
		Car->PlaceOnGround(Spot, H);
		RacePositions.push_back(Car->Sim->pos);
	}
	Player->Sim->arcade.allowed = !kEvents[0].stockClass;
	if (!Player->Sim->engineOn) { Player->Sim->toggleIgnition(); }
	Race.begin(gatesAlong(Line, 8, 9), 1, kEvents[0].reward, RacePositions);
	ResultTime = 0;
	bMap = false;
}

void ADroubGameMode::EndRace(bool bAborted)
{
	if (bAborted)
	{
		Race.abort();
		Say(T(TEXT("حبست السباق"), TEXT("Race cancelled")));
	}
	for (ADroubCar* R : Rivals) { if (R) { R->Destroy(); } }
	Rivals.Reset();
	RacePositions.clear();
	Player->Sim->arcade.allowed = true;
	SetGpsTo(District.courtyardNode);
	SaveGame();
}

void ADroubGameMode::Recover()
{
	Gate G;
	if (Race.phase == RaceSession::Phase::Countdown) { return; }
	if (Race.roadClosed() && Race.recovery(G)) { Player->PlaceOnGround(G.pos, G.heading); }
	else if (Race.roadClosed()) { Player->PlaceOnGround(District.sprint.at(20), District.sprint.heading(20)); }
	else
	{
		// Nearest road point, facing the way the car was already pointing.
		double Best = 1e18, Heading = 0;
		Vec3 Spot;
		for (const std::vector<Vec3>& L : District.lines)
		{
			Path P;
			P.set(L);
			double Off = 0;
			const double At = P.project(Player->Sim->pos, &Off);
			if (Off < Best) { Best = Off; Spot = P.at(At); Heading = P.heading(At); }
		}
		if (std::abs(wrapAngle(Heading - Player->Sim->yaw)) > UE_HALF_PI) { Heading = wrapAngle(Heading + UE_PI); }
		Player->PlaceOnGround(Spot, Heading);
	}
	if (Race.roadClosed() && !RacePositions.empty()) { Race.racers[0].last = Player->Sim->pos; }
}

void ADroubGameMode::StepWorld(float Dt)
{
	Clock.step(Dt);
	Weather.step(Dt, Clock.sun());

	Inputs In = PlayerInput;
	const bool bHold = Race.phase == RaceSession::Phase::Countdown;
	if (bHold) { In.handbrake = true; In.brake = 1; In.steer = 0; In.throttle = 0; In.boost = false; }
	Player->StepCar(Dt, In, Weather.wetness);

	for (int32 i = 0; i < Rivals.Num(); ++i)
	{
		std::vector<Vec3> Others{Player->Sim->pos};
		for (int32 j = 0; j < Rivals.Num(); ++j) { if (j != i) { Others.push_back(Rivals[j]->Sim->pos); } }
		Inputs Ai;
		if (bHold) { Ai.handbrake = true; }
		else { Ai = Drivers[i].drive(*Rivals[i]->Sim, District.sprint, Others, Weather.wetness, Dt); }
		Rivals[i]->StepCar(Dt, Ai, Weather.wetness);
		if (Drivers[i].needsReset) { Rivals[i]->PlaceOnGround(District.sprint.at(Drivers[i].along), District.sprint.heading(Drivers[i].along)); }
	}

	if (Race.roadClosed())
	{
		RacePositions[0] = Player->Sim->pos;
		for (int32 i = 0; i < Rivals.Num(); ++i) { RacePositions[i + 1] = Rivals[i]->Sim->pos; }
		const int Paid = Race.step(Dt, RacePositions, Player->Sim->velocity());
		if (!Race.roadClosed())
		{
			const EventInfo& E = kEvents[0];
			Profile.credits += Paid;
			Profile.reputation += Race.won ? 10 : 3;
			Profile.eventsWon.insert(E.id);  // F04 needs this sprint finished, not won
			const auto Best = Profile.records.find(E.id);
			if (Best == Profile.records.end() || Race.time < Best->second) { Profile.records[E.id] = Race.time; }
			Say(T(TEXT("كمّلت السباق"), TEXT("Finished")) + FString::Printf(TEXT("  •  %d / 4  •  %.2f s  •  +%d CR"), Race.racers[0].place, Race.racers[0].time, Paid), 8);
			ResultTime = 8;
			SaveGame();
		}
	}
	else if (Rivals.Num() > 0 && (ResultTime -= Dt) <= 0) { EndRace(false); }

	const Vec3& Pos = Player->Sim->pos;
	bInZone = len2(Pos - District.courtyard) < 13;
	const bool bWasGarage = bAtGarage;
	bAtGarage = len2(Pos - Vec3{-6, 0, 0}) < 9;
	if (bWasGarage && !bAtGarage) { SaveGame(); }
	Gps.update(District.graph, Pos, Open());
	if (Gps.active && Gps.remaining < 12) { Gps.active = false; }
	ShutterOpen = FMath::Min(1.f, ShutterOpen + Dt / 4);
	World->SetShutter(ShutterOpen);
	if ((SaveTimer += Dt) > 30 && !Race.roadClosed()) { SaveGame(); }
}

void ADroubGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Player || !Player->Sim || !World) { return; }
	Graphics.Tick(Dt);
	ToastTime -= Dt;
	ReadKeys(Dt);
	if (!bMenu) { StepWorld(Dt); }  // the menu pauses cars, race timer and world clock together
	const FVector At = Player->GetActorLocation();
	World->UpdateSky(bMenu ? 0.f : Dt, Clock, Weather, At);
	World->SetDetail(Graphics.Active());
	const bool bDark = Clock.lampsOn() || Weather.fog > 0.5;
	Player->UpdateVisuals(bMenu ? 0.f : Dt, bDark, bHighBeam, World->IsInTunnel(At));
	for (ADroubCar* R : Rivals) { R->UpdateVisuals(bMenu ? 0.f : Dt, bDark, false, World->IsInTunnel(R->GetActorLocation())); }
}

FString ADroubGameMode::SavePath() const { return FPaths::ProjectSavedDir() / TEXT("SaveGames/droub.sav"); }

void ADroubGameMode::SaveGame()
{
	if (!Player || !Player->Sim) { return; }
	SaveTimer = 0;
	Profile.minutes = Clock.minutes;
	Profile.weather = Weather.target;
	Profile.wetness = Weather.wetness;
	Profile.engineOn = Player->Sim->engineOn;
	if (!Race.roadClosed())
	{
		// Store the road point under the car, so a reload is always on solid ground.
		Profile.hasPosition = true;
		Profile.pos = Player->Sim->pos;
		Profile.pos.z -= Player->Sim->restHeight();
		Profile.yaw = Player->Sim->yaw;
	}
	// New file first, previous save kept as .bak: an interrupted save loses nothing.
	const FString Path = SavePath();
	const FString Text = UTF8_TO_TCHAR(Profile.toText().c_str());
	if (!FFileHelper::SaveStringToFile(Text, *(Path + TEXT(".new")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { return; }
	IFileManager& Files = IFileManager::Get();
	FString Old;
	droub::Profile Probe;
	if (FFileHelper::LoadFileToString(Old, *Path) && Probe.fromText(TCHAR_TO_UTF8(*Old))) { Files.Move(*(Path + TEXT(".bak")), *Path); }
	Files.Move(*Path, *(Path + TEXT(".new")));
}

void ADroubGameMode::LoadGame()
{
	for (const TCHAR* Ext : {TEXT(""), TEXT(".new"), TEXT(".bak")})
	{
		FString Text;
		if (FFileHelper::LoadFileToString(Text, *(SavePath() + Ext)) && Profile.fromText(TCHAR_TO_UTF8(*Text))) { break; }
	}
	Clock.minutes = Profile.minutes;
	Weather.target = Profile.weather;
	Weather.settle(Profile.wetness);
}

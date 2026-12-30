#include "DroubGameMode.h"
#include "DroubCar.h"
#include "DroubHud.h"
#include "DroubWalker.h"
#include "DroubWorldActor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

using namespace droub;

static Vec3 GarageBay() { return AlgiersCity::at(AlgiersCity::place("garage"), 1.2); }

ADroubGameMode::ADroubGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
}

void ADroubGameMode::BeginPlay()
{
	Super::BeginPlay();
	City = MakeUnique<AlgiersCity>();
	World = GetWorld()->SpawnActor<ADroubWorldActor>();
	World->Build(*City);
	LoadGame();
	Graphics.Load();
	const algiers::Place& Home = AlgiersCity::place("garage");
	SpawnCar(Profile.hasPosition ? Profile.pos : GarageBay(), Profile.hasPosition ? Profile.yaw : Home.yaw);
	if (Profile.engineOn) { Player->Sim->toggleIgnition(); }
	if (Profile.hasPosition && Profile.onFoot) { SpawnWalker(FVector(Profile.foot.x, Profile.foot.y, Profile.foot.z), FMath::RadiansToDegrees(Profile.footYaw)); }
	Hud = SNew(SDroubHud, this);
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Hud.ToSharedRef(), 10);
	GuideJob();
	Open(EDroubPanel::Warning);
	FParse::Value(FCommandLine::Get(), TEXT("DroubSmoke="), SmokeFile);
}

void ADroubGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveGame();
	if (Hud && GetWorld()->GetGameViewport()) { GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Hud.ToSharedRef()); }
	Hud.Reset();
	Super::EndPlay(Reason);
}

Vec3 ADroubGameMode::PlayerPos() const
{
	if (Walker) { const FVector F = Walker->Feet(); return {F.X, F.Y, F.Z}; }
	return Player->Sim->pos;
}

double ADroubGameMode::PlayerYaw() const { return Walker ? FMath::DegreesToRadians(Walker->ViewYaw()) : Player->Sim->yaw; }

void ADroubGameMode::SpawnCar(const Vec3& Ground, double Yaw)
{
	if (Player) { Player->Destroy(); }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Player = GetWorld()->SpawnActor<ADroubCar>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	static const FLinearColor Paints[] = {FLinearColor(0.006f, 0.010f, 0.022f), FLinearColor(0.62f, 0.62f, 0.60f), FLinearColor(0.33f, 0.02f, 0.02f), FLinearColor(0.02f, 0.10f, 0.28f)};
	const VehicleSpec* Spec = findVehicle(Profile.car);
	Player->Setup(*Spec, Paints[(Spec->year + Spec->cylinders) % 4], true);
	Player->SetPlate(UTF8_TO_TCHAR(Profile.plate(Profile.car).c_str()));
	Player->CameraMode = static_cast<EDroubCamera>(FMath::Clamp(Profile.driveCamera, 0, 3));
	Player->PlaceOnGround(Ground, Yaw);
	if (!Walker)
	{
		Player->SetOccupied(true);
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->Possess(Player); }
	}
}

void ADroubGameMode::SpawnWalker(const FVector& Ground, double YawDegrees)
{
	if (Walker) { return; }                          // one character, always
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Walker = GetWorld()->SpawnActor<ADroubWalker>(Ground * 100.0 + FVector(0, 0, 90), FRotator(0, YawDegrees, 0), P);
	Walker->FaceTo(YawDegrees);
	Walker->SetFirstPerson(Profile.walkCamera == 1);
	Walker->SetCarrying(Profile.hands.used() > 0);
	Player->SetOccupied(false);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->Possess(Walker); }
}

void ADroubGameMode::LeaveCar()
{
	FVector Spot[2];
	const bool bLeft = Player->DoorSpot(-1, Spot[0]), bRight = Player->DoorSpot(1, Spot[1]);
	int32 Down = 0;
	for (const double L : Player->Sim->load) { Down += L > 0; }
	const ExitResult R = tryExit(Player->Sim->speed(), Down, Player->Sim->roll, bLeft, bRight);
	if (R != ExitResult::Left && R != ExitResult::Right)
	{
		static const TCHAR* English[] = {TEXT(""), TEXT(""), TEXT("Stop the car first"), TEXT("The car is not steady"), TEXT("No room to get out here")};
		Say(T(UTF8_TO_TCHAR(exitMessageAr(R)), English[static_cast<int32>(R)]));
		return;
	}
	const int32 Side = R == ExitResult::Left ? 0 : 1;
	SpawnWalker(Spot[Side], FMath::RadiansToDegrees(Player->Sim->yaw) + (Side ? 90 : -90));
	PlayerInput = Inputs();
	GuideJob();
	SaveGame();
}

void ADroubGameMode::EnterCar()
{
	if (!Walker) { return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC) { PC->Possess(Player); }
	Walker->Destroy();
	Walker = nullptr;
	Player->SetOccupied(true);
	GuideJob();
	SaveGame();
}

void ADroubGameMode::Open(EDroubPanel P)
{
	Panel = P;
	if (P == EDroubPanel::Bakery) { for (int32& N : Basket) { N = 0; } }
	PlayerInput = Inputs();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		const bool bMouse = P != EDroubPanel::None;
		PC->SetShowMouseCursor(bMouse);
		if (bMouse) { PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)); }
		else { PC->SetInputMode(FInputModeGameOnly()); }
	}
}

void ADroubGameMode::Resume() { Open(EDroubPanel::None); }

void ADroubGameMode::AcceptWarning()
{
	Profile.warned = true;
	Open(EDroubPanel::Main);
}

void ADroubGameMode::PlayMode(bool bStory)
{
	// Same garage, same wallet. Only the guidance changes; a job in progress waits where it is.
	Profile.mode = bStory ? "story" : "free";
	if (bStory && Profile.bread.stage == BreadRun::Stage::Offered) { Profile.bread.accept(); }
	if (!bStory) { Gps.clear(); }
	GuideJob();
	SaveGame();
	Resume();
}

void ADroubGameMode::TakeWork()
{
	Profile.bread.accept();
	Profile.mode = "story";
	GuideJob();
	Resume();
}

void ADroubGameMode::GuideTo(const char* PlaceId)
{
	const algiers::Place& P = AlgiersCity::place(PlaceId);
	const bool bWalk = OnFoot() || !P.road;
	if (!Gps.set(*City, PlayerPos(), PlayerYaw(), P.node, bWalk)) { Say(T(TEXT("ما كاش طريق مفتوح لهاد البلاصة"), TEXT("No open road leads there"))); }
}

void ADroubGameMode::GuideJob()
{
	if (!Story() || !Profile.bread.active()) { return; }
	switch (Profile.bread.stage)
	{
	case BreadRun::Stage::GoToBakery: GuideTo("bakery"); break;
	case BreadRun::Stage::Drive: GuideTo("family"); break;
	default: Gps.clear(); break;
	}
}

void ADroubGameMode::AdvanceTime(double Minutes)
{
	Clock.advance(Minutes);                          // a preview: job timers do not move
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

int32 ADroubGameMode::BasketTotal() const
{
	int32 Sum = 0;
	for (int32 i = 0; i < 4; ++i) { Sum += Basket[i] * kBakeryGoods[i].price; }
	return Sum;
}

void ADroubGameMode::ChangeBasket(int32 Index, int32 By) { Basket[Index] = FMath::Clamp(Basket[Index] + By, 0, 8); }

void ADroubGameMode::PayBasket()
{
	int32 Space = 0;
	for (int32 i = 0; i < 4; ++i) { Space += Basket[i] * kBakeryGoods[i].space; }
	if (Space == 0) { return; }
	if (Profile.hands.used() + Space > Profile.hands.room) { Say(T(TEXT("يديك عامرين، حطّ القش في الكوفر"), TEXT("Your hands are full. Use the boot"))); return; }
	if (BasketTotal() > Profile.wallet.balance()) { Say(T(TEXT("ما عندكش دراهم كافية"), TEXT("Not enough money"))); return; }
	// The basket is checked as a whole above, then each line has its own receipt.
	const std::string Id = "bakery." + std::to_string(Profile.wallet.receipts.size()) + "." + std::to_string(++BasketNumber) + ".";
	for (int32 i = 0; i < 4; ++i)
	{
		if (Basket[i] > 0 && Profile.bakery.buy(Profile.wallet, Profile.hands, kBakeryGoods[i].id, Basket[i], Id + kBakeryGoods[i].id, true, Clock.minutes) != Buy::Done) { Say(T(TEXT("ما بقاش منها"), TEXT("Sold out"))); }
		Basket[i] = 0;
	}
	if (Walker) { Walker->SetCarrying(Profile.hands.used() > 0); }
	SaveGame();
}

void ADroubGameMode::BuyShownCar()
{
	const VehicleSpec& V = kVehicles[ShownCar];
	const CarDeal D = Profile.buyCar(V.code, true);
	if (D == CarDeal::NoMoney) { Say(T(TEXT("مازال خاصّك: "), TEXT("Still needed: ")) + FString::Printf(TEXT("%d DZD"), V.priceDzd - Profile.wallet.balance())); }
	if (D == CarDeal::Done) { Say(T(TEXT("مبروك عليك!"), TEXT("It is yours!"))); SaveGame(); }
}

void ADroubGameMode::SellShownCar()
{
	const CarDeal D = Profile.sellCar(kVehicles[ShownCar].code, true);
	if (D == CarDeal::LastCar) { Say(T(TEXT("هادي آخر طوموبيل عندك"), TEXT("This is your last car"))); }
	if (D == CarDeal::InUse) { Say(T(TEXT("راك تسوق فيها. بدّل قبل"), TEXT("You are using it. Switch first"))); }
	if (D == CarDeal::Done) { SaveGame(); }
}

void ADroubGameMode::DriveShownCar()
{
	const std::string Code = kVehicles[ShownCar].code;
	if (!Profile.owns(Code) || Code == Profile.car) { return; }
	if (Profile.boot.used() > 0) { Say(T(TEXT("خوّي الكوفر قبل"), TEXT("Empty the boot first"))); return; }
	Profile.car = Code;
	SpawnCar(GarageBay(), AlgiersCity::place("garage").yaw);
	SaveGame();
}

FString ADroubGameMode::Objective() const
{
	if (!Story()) { return FString(); }
	switch (Profile.bread.stage)
	{
	case BreadRun::Stage::GoToBakery: return T(TEXT("الخبز يبرد!  —  روح للكوشة وجيب خبز العايلة"), TEXT("Pick up the family's bread at the bakery"));
	case BreadRun::Stage::CarryToCar: return T(TEXT("حطّ القش في الكوفر"), TEXT("Load the bread into the boot"));
	case BreadRun::Stage::Drive: return T(TEXT("وصّل الخبز للدار قبل العشا"), TEXT("Drive the bread home before dinner"));
	case BreadRun::Stage::CarryToDoor: return T(TEXT("دّي الخبز للباب"), TEXT("Carry the bread to the door"));
	case BreadRun::Stage::Done: return T(TEXT("خلاص! عندك خدمة وحدة أخرى إذا حبيت: نحوس على خدمة"), TEXT("Done! Choose Work for another run"));
	default: return FString();
	}
}

FString ADroubGameMode::Prompt() const
{
	if (!OnFoot())
	{
		if (!Player->Sim->engineOn && Player->Sim->speed() < 0.5) { return T(TEXT("[I] شعّل الموتور     [G] اهبط"), TEXT("[I] Start the engine     [G] Get out")); }
		return FString();
	}
	switch (Target)
	{
	case EDroubTarget::Baker: return T(TEXT("[E] اهدر مع مول الحانوت"), TEXT("[E] Talk to the baker"));
	case EDroubTarget::FamilyDoor: return T(TEXT("[E] دقّ الباب"), TEXT("[E] Knock on the door"));
	case EDroubTarget::Boot: return Profile.hands.used() > 0 ? T(TEXT("[E] حطّ القش في الكوفر     [G] اركب"), TEXT("[E] Put it in the boot     [G] Get in")) : T(TEXT("[E] خرّج القش من الكوفر     [G] اركب"), TEXT("[E] Take it out of the boot     [G] Get in"));
	case EDroubTarget::Workshop: return T(TEXT("[E] سيارات الڨاراج"), TEXT("[E] Garage cars"));
	case EDroubTarget::Car: return T(TEXT("[G] اركب"), TEXT("[G] Get in"));
	default: return FString();
	}
}

void ADroubGameMode::FindTarget()
{
	Target = EDroubTarget::None;
	if (!Walker) { return; }
	const FVector Feet = Walker->Feet(), Eye = Walker->Eyes();
	FVector Face = Walker->ViewDirection();
	Face.Z = 0;
	Face = Face.GetSafeNormal2D();
	double Best = 1e9;
	const auto Try = [&](EDroubTarget Kind, const FVector& At, double Range, double Height)
	{
		const double D = FVector::Dist2D(At, Feet);
		const FVector To = (At - Feet).GetSafeNormal2D();
		if (D > Range || D >= Best || (D > 0.8 && FVector::DotProduct(To, Face) < 0.35) || FMath::Abs(At.Z - Feet.Z) > 1.2) { return; }
		// Never through a wall: the last 40 cm may be the counter or the door itself.
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(DroubReach), false, Walker);
		const FVector End = (At + FVector(0, 0, Height)) * 100.0;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Eye, End, FCollisionObjectQueryParams(ECC_WorldStatic), Q) && FVector::Dist2D(Hit.ImpactPoint, End) > 40) { return; }
		Best = D;
		Target = Kind;
	};
	const auto Spot = [](const char* Id, double Ahead, double Side) { const Vec3 P = AlgiersCity::at(AlgiersCity::place(Id), Ahead, Side); return FVector(P.x, P.y, 0); };
	const algiers::Place &Home = AlgiersCity::place("garage"), &House = AlgiersCity::place("family");
	Try(EDroubTarget::Baker, Spot("bakery", -0.95, -0.4), 1.9, 1.25);
	Try(EDroubTarget::FamilyDoor, Spot("family", House.deep / 2 - 0.6, 0), 2.0, 1.2);
	Try(EDroubTarget::Workshop, Spot("garage", -Home.deep / 2 + 1.3, 0), 1.9, 1.2);
	Try(EDroubTarget::Boot, Player->BootSpot(), 1.3, 0.8);
	const Vec3 C = Player->Sim->pos;
	Try(EDroubTarget::Car, FVector(C.x, C.y, C.z - Player->Sim->restHeight()), 2.6, 0.9);
}

void ADroubGameMode::Interact()
{
	BreadRun& Job = Profile.bread;
	switch (Target)
	{
	case EDroubTarget::Baker:
		if (!Profile.bakery.open(Clock.minutes)) { Say(T(TEXT("راني غلقت. نحلّ على الستة"), TEXT("Closed. We open at six"))); return; }
		if (Story() && Job.stage == BreadRun::Stage::GoToBakery)
		{
			if (Job.collect(Profile.hands)) { Say(T(TEXT("خالتي زهرة: ها هو خبز العايلة، مخلّص. ما تخلّيهش يبرد!"), TEXT("Zohra: the family's bread, already paid. Don't let it get cold!")), 6); }
			else { Say(T(TEXT("يديك عامرين، حطّ القش في الكوفر"), TEXT("Your hands are full. Use the boot"))); }
			break;
		}
		Say(T(TEXT("خالتي زهرة: أهلا وليدي، واش تحب تشري؟"), TEXT("Zohra: hello dear, what would you like?")));
		Open(EDroubPanel::Bakery);
		return;
	case EDroubTarget::FamilyDoor:
		if (Story() && Job.deliver(Profile.hands, Profile.wallet))
		{
			Say(T(TEXT("يعطيك الصحة!"), TEXT("Thank you!")) + FString::Printf(TEXT("\n%d - %d = %d DZD"), Job.bill.gross, Job.bill.fuel, Job.bill.net) + T(TEXT("\nالدخل - المازوت = الصافي"), TEXT("\npay - fuel = net")), 9);
		}
		else { Say(T(TEXT("ما كان حتى واحد"), TEXT("Nobody answers"))); }
		break;
	case EDroubTarget::Boot:
		if (Job.load(Profile.hands, Profile.boot) || Job.unload(Profile.hands, Profile.boot)) { break; }
		{
			Bag& From = Profile.hands.used() > 0 ? Profile.hands : Profile.boot;
			Bag& To = &From == &Profile.hands ? Profile.boot : Profile.hands;
			const std::map<std::string, int> Items = From.items;
			for (const auto& I : Items) { if (I.first != kFamilyOrder.id && To.add(I.first, I.second)) { From.take(I.first, I.second); } }
		}
		break;
	case EDroubTarget::Workshop: Open(EDroubPanel::Garage); return;
	default: return;
	}
	Walker->SetCarrying(Profile.hands.used() > 0);
	GuideJob();
	SaveGame();
}

void ADroubGameMode::ReadKeys(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Player) { return; }
	const auto Hit = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	if (Hit(EKeys::Escape) || Hit(EKeys::P) || Hit(EKeys::Gamepad_Special_Right))
	{
		if (Panel == EDroubPanel::Warning) { return; }
		if (Panel == EDroubPanel::None) { Open(EDroubPanel::Main); }
		else if (Panel == EDroubPanel::StoreItem) { Open(EDroubPanel::Store); }
		else { Resume(); }
	}
	if (Hit(EKeys::M) || Hit(EKeys::Gamepad_Special_Left))
	{
		if (Panel == EDroubPanel::None) { Open(EDroubPanel::Map); }
		else if (Panel == EDroubPanel::Map) { Resume(); }
	}
	if (Panel != EDroubPanel::None) { PlayerInput = Inputs(); return; }  // an open panel owns the keys

	float X = 0, Y = 0;
	PC->GetInputMouseDelta(X, Y);
	const auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	const auto Stick = [PC](const FKey& K) { const float V = PC->GetInputAnalogKeyState(K); return FMath::Abs(V) > 0.15f ? V : 0.f; };
	const float Keys = (Down(EKeys::PageDown) ? 1.f : 0.f) - (Down(EKeys::Delete) ? 1.f : 0.f);
	const float LookX = (X * 2.2f + (Stick(EKeys::Gamepad_RightX) + Keys) * 150.f * Dt) * LookSpeed;
	const float LookY = (Y * 2.2f + Stick(EKeys::Gamepad_RightY) * 110.f * Dt) * LookSpeed * (bInvertLook ? -1.f : 1.f);
	if (Walker) { Walker->Look(LookX, LookY); WalkKeys(Dt); }
	else
	{
		Player->Look(LookX, LookY, Dt, Hit(EKeys::Home) || Hit(EKeys::Gamepad_RightThumbstick), Down(EKeys::End) || Down(EKeys::MiddleMouseButton));
		DriveKeys(Dt);
	}
}

void ADroubGameMode::WalkKeys(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const auto Hit = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	const auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	const auto Axis = [&](const FKey& Plus, const FKey& Minus, const FKey& Pad)
	{
		const double Stick = PC->GetInputAnalogKeyState(Pad);
		return FMath::Clamp((Down(Plus) ? 1.0 : 0.0) - (Down(Minus) ? 1.0 : 0.0) + (FMath::Abs(Stick) > 0.15 ? Stick : 0.0), -1.0, 1.0);
	};
	const FVector2D Move(Axis(bZqsd ? EKeys::Z : EKeys::W, EKeys::S, EKeys::Gamepad_LeftY), Axis(EKeys::D, bZqsd ? EKeys::Q : EKeys::A, EKeys::Gamepad_LeftX));
	Walker->Walk(Move, Down(EKeys::LeftShift) || Down(EKeys::Gamepad_LeftThumbstick), Down(EKeys::LeftAlt), Dt);
	if (Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Bottom)) { Walker->Jump(); }
	if (Down(EKeys::LeftControl) || Down(EKeys::Gamepad_FaceButton_Right)) { Walker->Crouch(); }
	else { Walker->UnCrouch(); }
	if (Hit(EKeys::MouseScrollUp)) { Walker->CameraDistance = FMath::Max(160.f, Walker->CameraDistance - 40.f); }
	if (Hit(EKeys::MouseScrollDown)) { Walker->CameraDistance = FMath::Min(560.f, Walker->CameraDistance + 40.f); }
	if (Hit(EKeys::C) || Hit(EKeys::V) || Hit(EKeys::Gamepad_RightThumbstick))
	{
		Profile.walkCamera = Hit(EKeys::V) ? 1 : 1 - Profile.walkCamera;
		Walker->SetFirstPerson(Profile.walkCamera == 1);
	}
	if (Hit(EKeys::H)) { Player->Signals.toggleHazards(); }
	if (Hit(EKeys::R)) { Recover(); }
	FindTarget();
	if (Hit(EKeys::E) || Hit(EKeys::Gamepad_FaceButton_Left)) { Interact(); }
	else if ((Hit(EKeys::G) || Hit(EKeys::Gamepad_FaceButton_Top)) && (Target == EDroubTarget::Car || Target == EDroubTarget::Boot)) { EnterCar(); }
}

void ADroubGameMode::DriveKeys(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const auto Hit = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	const auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	const auto Up = [PC](const FKey& K) { return PC->WasInputKeyJustReleased(K); };
	VehicleSim& Car = *Player->Sim;
	// ZQSD drivers keep Z for the throttle and Q for steering, so the keys next to them take over the rest.
	const FKey Gas = bZqsd ? EKeys::Z : EKeys::W, Left = bZqsd ? EKeys::Q : EKeys::A, GearDown = bZqsd ? EKeys::A : EKeys::Q, SignalL = bZqsd ? EKeys::W : EKeys::Z;

	const double StickX = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const double Dead = 0.15;
	double Steer = (Down(EKeys::D) || Down(EKeys::Right) ? 1 : 0) - (Down(Left) || Down(EKeys::Left) ? 1 : 0);
	if (FMath::Abs(StickX) > Dead) { Steer = FMath::Sign(StickX) * (FMath::Abs(StickX) - Dead) / (1 - Dead); }
	PlayerInput.steer = FMath::FInterpTo(PlayerInput.steer, Steer, static_cast<double>(Dt), Steer == 0 ? 10.0 : 6.0);
	PlayerInput.throttle = FMath::Max<double>(Down(Gas) || Down(EKeys::Up) ? 1 : 0, PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
	PlayerInput.brake = FMath::Max<double>(Down(EKeys::S) || Down(EKeys::Down) ? 1 : 0, PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
	PlayerInput.handbrake = Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Right);
	PlayerInput.boost = Down(EKeys::LeftShift) || Down(EKeys::Gamepad_FaceButton_Bottom);

	if (Hit(EKeys::I) || Hit(EKeys::Gamepad_DPad_Up)) { Car.toggleIgnition(); }
	if (Hit(EKeys::L) || Hit(EKeys::Gamepad_DPad_Down)) { Player->CycleLights(); }
	bHighBeam = Down(EKeys::B);
	if (Hit(SignalL) || Hit(EKeys::Gamepad_DPad_Left)) { Player->Signals.press(-1); }
	if (Hit(EKeys::X) || Hit(EKeys::Gamepad_DPad_Right)) { Player->Signals.press(1); }
	if (Up(SignalL) || Up(EKeys::X) || Up(EKeys::Gamepad_DPad_Left) || Up(EKeys::Gamepad_DPad_Right)) { Player->Signals.release(); }
	if (Hit(EKeys::H)) { Player->Signals.toggleHazards(); }
	if (Hit(EKeys::MouseScrollUp)) { Player->ChaseDistance = FMath::Max(0.6f, Player->ChaseDistance - 0.1f); }
	if (Hit(EKeys::MouseScrollDown)) { Player->ChaseDistance = FMath::Min(2.f, Player->ChaseDistance + 0.1f); }
	if (Hit(EKeys::C)) { Player->CycleCamera(); }
	if (Hit(EKeys::V)) { Player->CameraMode = EDroubCamera::Cockpit; }
	Profile.driveCamera = static_cast<int32>(Player->CameraMode);
	if (Hit(EKeys::T))
	{
		Car.assists.automatic = !Car.assists.automatic;
		Say(Car.assists.automatic ? T(TEXT("فيتاس أوتوماتيك"), TEXT("Automatic gears")) : T(TEXT("فيتاس مانويل"), TEXT("Manual gears")));
	}
	if (!Car.assists.automatic && (Hit(EKeys::F) || Hit(EKeys::Gamepad_RightShoulder))) { Car.shift(1); }
	if (!Car.assists.automatic && (Hit(GearDown) || Hit(EKeys::Gamepad_LeftShoulder))) { Car.shift(-1); }
	if (Hit(EKeys::R)) { Recover(); }
	if (Hit(EKeys::G) || Hit(EKeys::Gamepad_FaceButton_Top)) { LeaveCar(); }
}

void ADroubGameMode::Recover()
{
	// Always the player's own choice, never automatic.
	const Vec3 P = PlayerPos();
	const RoadHit H = City->nearest(P, true);
	if (H.way < 0) { return; }
	const algiers::Way& W = algiers::kWays[H.way];
	const Vec3 A = AlgiersCity::node(algiers::kWayNodes[W.first + H.seg]), B = AlgiersCity::node(algiers::kWayNodes[W.first + H.seg + 1]);
	const Vec3 At = A + (B - A) * H.t;
	double Yaw = AlgiersCity::headingBetween(A, B);
	if (Walker)
	{
		Walker->SetActorLocation(FVector(At.x, At.y, At.z) * 100.0 + FVector(0, 0, 100));
		return;
	}
	if (!W.oneway && std::abs(wrapAngle(Yaw - Player->Sim->yaw)) > UE_HALF_PI) { Yaw = wrapAngle(Yaw + UE_PI); }
	Player->PlaceOnGround(At, Yaw);
}

void ADroubGameMode::StepWorld(float Dt)
{
	Clock.step(Dt);
	Weather.step(Dt, Clock.sun());

	Inputs In = PlayerInput;
	if (Walker) { In = Inputs(); In.handbrake = true; }  // a parked car stays where it was left
	const Vec3 Was = Player->Sim->pos;
	Player->StepCar(Dt, In, Weather.wetness);
	const double Metres = dist3(Was, Player->Sim->pos);
	OwnedCar& Mine = Profile.garage[Profile.car];
	Mine.km += Metres / 1000;
	if (Player->LastImpact > 4) { Mine.damage = clamp01(Mine.damage + (Player->LastImpact - 4) * 0.01); }
	if (Story()) { Profile.bread.step(Dt * Clock.gameSecondsPerSecond() / 60, Metres, Player->Sim->lastAccel, Player->LastImpact); }

	const Vec3 Pos = PlayerPos();
	Gps.update(*City, Pos, PlayerYaw(), Dt);
	if (Gps.active && Gps.remaining < (Gps.walking ? 5 : 14)) { Gps.clear(); }

	const algiers::Place &Home = AlgiersCity::place("garage"), &Shop = AlgiersCity::place("bakery");
	const bool bNearHome = len2(Pos - Vec3{Home.x / 100.0, Home.y / 100.0, 0}) < 22 || len2(Player->Sim->pos - Vec3{Home.x / 100.0, Home.y / 100.0, 0}) < 9;
	ShutterOpen = FMath::Clamp(ShutterOpen + (bNearHome ? Dt : -Dt) / 4, 0.f, 1.f);
	World->SetShutter(ShutterOpen);
	// The door opens for customers in working hours, and always for somebody who wants to leave.
	const Vec3 Door = AlgiersCity::at(Shop, Shop.deep / 2);
	const Vec3 Rel = Pos - Vec3{Shop.x / 100.0, Shop.y / 100.0, 0};
	const bool bInside = std::abs(Rel.x * std::cos(Shop.yaw) + Rel.y * std::sin(Shop.yaw)) < Shop.deep / 2 && std::abs(-Rel.x * std::sin(Shop.yaw) + Rel.y * std::cos(Shop.yaw)) < Shop.wide / 2;
	const bool bWant = Walker && len2(Pos - Door) < 2.6 && (bInside || Profile.bakery.open(Clock.minutes));
	if (Walker && !bInside && len2(Pos - Door) < 2.2 && !Profile.bakery.open(Clock.minutes) && ToastTime <= 0) { Say(T(TEXT("مغلوقة. تحلّ على 06:00"), TEXT("Closed. Opens at 06:00"))); }
	DoorOpen = FMath::Clamp(DoorOpen + (bWant ? Dt : -Dt) * 2.2f, 0.f, 1.f);
	World->SetBakeryDoor(DoorOpen);
	if ((SaveTimer += Dt) > 30) { SaveGame(); }
}

void ADroubGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Player || !Player->Sim || !World) { return; }
	Graphics.Tick(Dt);
	ToastTime -= Dt;
	if (!SmokeFile.IsEmpty()) { SmokeTest(); }
	++FpsFrames;
	if ((FpsTimer += Dt) >= 0.25f)                   // four honest readings per second
	{
		Fps = FpsFrames / FpsTimer;
		FrameMs = 1000.f * FpsTimer / FpsFrames;
		FpsTimer = 0;
		FpsFrames = 0;
	}
	ReadKeys(Dt);
	const bool bPaused = Panel != EDroubPanel::None;
	if (!SmokeFile.IsEmpty() && SmokeFrame > 120 && SmokeFrame < 400) { PlayerInput.throttle = SmokeFrame < 220 ? 0.5 : 0; PlayerInput.brake = SmokeFrame < 220 ? 0 : 1; }
	if (!bPaused) { StepWorld(Dt); }
	if (Walker)
	{
		Walker->GetCharacterMovement()->SetComponentTickEnabled(!bPaused);
		Walker->UpdateFigure(bPaused ? 0.f : Dt);
	}
	const Vec3 P = PlayerPos();
	World->UpdateSky(bPaused ? 0.f : Dt, Clock, Weather, FVector(P.x, P.y, P.z) * 100.0);
	World->SetDetail(Graphics.Active());
	Player->UpdateVisuals(bPaused ? 0.f : Dt, Clock.lampsOn() || Weather.fog > 0.5, bHighBeam && !Walker, false);
}

void ADroubGameMode::SmokeTest()
{
	// The build runs this in the packaged game: start the engine, drive, get out, get back in, report and quit.
	++SmokeFrame;
	if (SmokeFrame == 60) { Profile.warned = true; PlayMode(false); if (!Player->Sim->engineOn) { Player->Sim->toggleIgnition(); } }
	const Vec3 Bay = GarageBay();
	if (SmokeFrame > 120 && SmokeFrame < 400) { SmokeMoved = FMath::Max(SmokeMoved, len2(Player->Sim->pos - Bay)); }
	if (SmokeFrame == 500) { LeaveCar(); bSmokeWalked = OnFoot(); }
	if (SmokeFrame == 560) { EnterCar(); }
	if (SmokeFrame < 620) { return; }
	const bool bGround = Player->Sim->pos.z > -1 && Player->Sim->pos.z < 3;
	const bool bOk = SmokeMoved > 3 && bSmokeWalked && !OnFoot() && bGround;
	FFileHelper::SaveStringToFile(FString(bOk ? TEXT("PASS") : TEXT("FAIL")) + FString::Printf(TEXT(" moved %.1f m, walked %d, height %.2f, %.0f fps"), SmokeMoved, bSmokeWalked ? 1 : 0, Player->Sim->pos.z, Fps), *SmokeFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	SmokeFile = FString();
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}

FString ADroubGameMode::SavePath() const { return FPaths::ProjectSavedDir() / TEXT("SaveGames/Droub-0.1.4.sav"); }

void ADroubGameMode::SaveGame()
{
	if (!Player || !Player->Sim) { return; }
	if (!SmokeFile.IsEmpty()) { return; }
	SaveTimer = 0;
	Profile.minutes = Clock.minutes;
	Profile.weather = Weather.target;
	Profile.wetness = Weather.wetness;
	Profile.engineOn = Player->Sim->engineOn;
	Profile.hasPosition = true;
	Profile.pos = Player->Sim->pos;
	Profile.pos.z -= Player->Sim->restHeight();
	Profile.yaw = Player->Sim->yaw;
	Profile.onFoot = OnFoot();
	Profile.foot = PlayerPos();
	Profile.footYaw = PlayerYaw();
	// New file first, previous save kept as .bak. Saves from other versions have other names and are never touched.
	const FString Path = SavePath();
	const FString Text = UTF8_TO_TCHAR(Profile.toText().c_str());
	if (!FFileHelper::SaveStringToFile(Text, *(Path + TEXT(".new")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { return; }
	IFileManager& Files = IFileManager::Get();
	FString Old;
	droub::Profile Probe;
	if (FFileHelper::LoadFileToString(Old, *Path) && Probe.fromText(TCHAR_TO_UTF8(*Old)))
	{
		Files.Move(*(Path + TEXT(".bak")), *Path);
	}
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

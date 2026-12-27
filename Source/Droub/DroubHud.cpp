#include "DroubHud.h"
#include "DroubCar.h"
#include "DroubGameMode.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace droub;

namespace
{
	const FLinearColor Ink(0.01f, 0.012f, 0.016f, 0.78f), Accent(0.98f, 0.62f, 0.10f), Paper(0.93f, 0.93f, 0.90f), Route(0.10f, 0.85f, 0.45f);
	FSlateFontInfo Font(int32 Size, bool bBold = true) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }
	const FSlateBrush* White() { return FCoreStyle::Get().GetBrush("GenericWhiteBox"); }
}

void SDroubMap::Construct(const FArguments& Args, ADroubGameMode* InGame)
{
	Game = InGame;
	bFull = Args._Full;
	SetCanTick(false);
	SetClipping(EWidgetClipping::ClipToBounds);
}

int32 SDroubMap::OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const ADroubGameMode* G = Game.Get();
	if (!G || !G->Player || !G->Player->Sim) { return Layer; }
	const FVector2D Size(Geo.GetLocalSize());
	FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(), White(), ESlateDrawEffect::None, Ink);
	const VehicleSim& Car = *G->Player->Sim;
	// Minimap: heading up, 0.35 px per metre. Full map: north up, whole district.
	const double Scale = bFull ? FMath::Min(Size.X / 1500.0, Size.Y / 1200.0) : 0.35;
	const Vec3 Centre = bFull ? Vec3{620, 290, 0} : Car.pos;
	const double Turn = bFull ? 0 : -Car.yaw - UE_HALF_PI;
	const auto At = [&](const Vec3& P)
	{
		const double X = (P.x - Centre.x) * Scale, Y = (P.y - Centre.y) * Scale;
		return FVector2D(Size.X / 2 + X * FMath::Cos(Turn) - Y * FMath::Sin(Turn), Size.Y / 2 + X * FMath::Sin(Turn) + Y * FMath::Cos(Turn));
	};
	const auto Lines = [&](const std::vector<Vec3>& L, const FLinearColor& C, float Width, int32 On)
	{
		TArray<FVector2D> P;
		for (const Vec3& V : L) { P.Add(At(V)); }
		if (P.Num() > 1) { FSlateDrawElement::MakeLines(Out, On, Geo.ToPaintGeometry(), P, ESlateDrawEffect::None, C, true, Width); }
	};
	for (size_t i = 0; i < G->District.lines.size(); ++i) { Lines(G->District.lines[i], FLinearColor(0.45f, 0.47f, 0.50f), G->District.roads[i].highway ? 7.f : 4.f, Layer + 1); }
	if (G->Race.roadClosed()) { Lines(G->District.sprint.pts, Accent, 4.f, Layer + 2); }
	else if (G->Gps.active)
	{
		std::vector<Vec3> Ahead{Car.pos};
		const double Done = G->Gps.path.length() - G->Gps.remaining;
		for (size_t i = 0; i < G->Gps.path.pts.size(); ++i) { if (G->Gps.path.s[i] > Done) { Ahead.push_back(G->Gps.path.pts[i]); } }
		Lines(Ahead, Route, 4.f, Layer + 2);
	}
	const auto Dot = [&](const Vec3& P, const FLinearColor& C, float R)
	{
		const FVector2D D = At(P);
		FSlateDrawElement::MakeBox(Out, Layer + 3, Geo.ToPaintGeometry(FVector2D(R * 2, R * 2), FSlateLayoutTransform(FVector2D(D.X - R, D.Y - R))), White(), ESlateDrawEffect::None, C);
	};
	Dot(G->District.garage, FLinearColor(0.2f, 0.5f, 1.f), 5);
	Dot(G->District.courtyard, Accent, 6);
	for (const ADroubCar* R : G->Rivals) { if (R && R->Sim) { Dot(R->Sim->pos, FLinearColor(0.95f, 0.15f, 0.1f), 4); } }
	const Vec3 F = Car.forward(), Rt = Car.right();
	const double K = 9 / Scale;
	const std::vector<Vec3> Arrow{Car.pos + F * K, Car.pos - F * (K * 0.7) + Rt * (K * 0.6), Car.pos - F * (K * 0.3), Car.pos - F * (K * 0.7) - Rt * (K * 0.6), Car.pos + F * K};
	Lines(Arrow, FLinearColor::White, 3.f, Layer + 4);
	return Layer + 4;
}

void SDroubHud::Construct(const FArguments& Args, ADroubGameMode* InGame)
{
	Game = InGame;
	const TWeakObjectPtr<ADroubGameMode> W = Game;
	using FRead = TFunction<FString(ADroubGameMode&)>;
	using FTest = TFunction<bool(ADroubGameMode&)>;
	const auto Label = [W](FRead Read, int32 Size, FLinearColor Colour)
	{
		return SNew(STextBlock).Font(Font(Size)).ColorAndOpacity(Colour).ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.6f))
			.Text_Lambda([W, Read]() { ADroubGameMode* G = W.Get(); return FText::FromString(G && G->Player && G->Player->Sim ? Read(*G) : FString()); });
	};
	const auto When = [W](FTest Test) { return TAttribute<EVisibility>::CreateLambda([W, Test]() { ADroubGameMode* G = W.Get(); return G && G->Player && Test(*G) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }); };
	const auto WhenMenu = [W](FTest Test) { return TAttribute<EVisibility>::CreateLambda([W, Test]() { ADroubGameMode* G = W.Get(); return G && G->Player && Test(*G) ? EVisibility::Visible : EVisibility::Collapsed; }); };
	const auto Button = [W, Label](FRead Read, TFunction<void(ADroubGameMode&)> Do, FLinearColor Back)
	{
		return SNew(SBox).Padding(FMargin(0, 5)).WidthOverride(460)
			[ SNew(SButton).ButtonColorAndOpacity(Back).HAlign(HAlign_Center).ContentPadding(FMargin(14, 9))
				.OnClicked_Lambda([W, Do]() { if (ADroubGameMode* G = W.Get()) { Do(*G); } return FReply::Handled(); })
				[ Label(Read, 18, Paper) ] ];
	};
	const FLinearColor Slate(0.07f, 0.08f, 0.10f);

	const TSharedRef<SVerticalBox> Menu = SNew(SVerticalBox);
	const auto Row = [&Menu](const TSharedRef<SWidget>& Item) { Menu->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Item ]; };
	Row(Label([](ADroubGameMode&) { return FString(TEXT("دروب DZ")); }, 44, Accent));
	Row(Label([](ADroubGameMode& G) { return G.T(TEXT("من الحومة للقمّة"), TEXT("From the neighbourhood to the top")); }, 16, Paper));
	for (int32 i = 0; i < 3; ++i)
	{
		Row(Button([i](ADroubGameMode& G) { return FString(G.Graphics.Active() == i ? TEXT("◆  ") : TEXT("")) + FDroubGraphics::Label(i); }, [i](ADroubGameMode& G) { G.Graphics.Preview(i); }, Slate));
	}
	Row(SNew(SBox).Visibility(WhenMenu([](ADroubGameMode& G) { return G.Graphics.IsPending(); }))
		[ Button([](ADroubGameMode& G) { return G.T(TEXT("خلّي هاد الإعدادات"), TEXT("Keep these settings")) + FString::Printf(TEXT("  (%d)"), G.Graphics.SecondsLeft()); }, [](ADroubGameMode& G) { G.Graphics.Confirm(); }, FLinearColor(0.05f, 0.35f, 0.18f)) ]);
	Row(Button([](ADroubGameMode& G) { return G.T(TEXT("ضبابية الحركة: "), TEXT("Motion blur: ")) + (G.Graphics.bMotionBlur ? G.T(TEXT("شاعلة"), TEXT("on")) : G.T(TEXT("طافية"), TEXT("off"))); }, [](ADroubGameMode& G) { G.Graphics.SetMotionBlur(!G.Graphics.bMotionBlur); }, Slate));
	Row(SNew(SBox).Visibility(WhenMenu([](ADroubGameMode& G) { return G.bAtGarage; }))
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()[ Button([](ADroubGameMode&) { return FString(TEXT("Homa 1.4")); }, [](ADroubGameMode& G) { G.SelectStarter(0); }, Slate) ]
				+ SHorizontalBox::Slot()[ Button([](ADroubGameMode&) { return FString(TEXT("Atlas S")); }, [](ADroubGameMode& G) { G.SelectStarter(1); }, Slate) ]
				+ SHorizontalBox::Slot()[ Button([](ADroubGameMode&) { return FString(TEXT("Djur Rally")); }, [](ADroubGameMode& G) { G.SelectStarter(2); }, Slate) ] ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Button([](ADroubGameMode& G) { return G.T(TEXT("زيد ساعة"), TEXT("Advance one hour")); }, [](ADroubGameMode& G) { G.AdvanceTime(60); }, Slate) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Button([](ADroubGameMode& G) { return G.T(TEXT("الطقس الجاي: "), TEXT("Next weather: ")) + UTF8_TO_TCHAR(G.Weather.target.c_str()); }, [](ADroubGameMode& G) { G.NextWeather(); }, Slate) ] ]);
	Row(Button([](ADroubGameMode& G) { return G.T(TEXT("English"), TEXT("العربية")); }, [](ADroubGameMode& G) { G.bArabic = !G.bArabic; }, Slate));
	Row(Button([](ADroubGameMode& G) { return G.T(TEXT("كمّل السياقة"), TEXT("Drive")); }, [](ADroubGameMode& G) { G.SetMenu(false); }, FLinearColor(0.40f, 0.20f, 0.02f)));
	Row(Button([](ADroubGameMode& G) { return G.T(TEXT("اخرج من اللعبة"), TEXT("Quit")); }, [](ADroubGameMode& G) { UKismetSystemLibrary::QuitGame(&G, nullptr, EQuitPreference::Quit, false); }, Slate));

	const auto Panel = [](const TSharedRef<SWidget>& Content, const FMargin& Pad) { return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Ink).Padding(Pad)[ Content ]; };

	ChildSlot
	[
		SNew(SOverlay)
		// Speed, bottom right
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(28)
		[ Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(G.Player->Sim->speedKmh())); }, 40, Paper) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G)
				{
					const VehicleSim& S = *G.Player->Sim;
					const FString Gear = S.gear < 0 ? TEXT("R") : S.gear == 0 ? TEXT("N") : FString::FromInt(S.gear);
					FString Line = FString::Printf(TEXT("%s   %d RPM"), *Gear, FMath::RoundToInt(S.rpm / 50) * 50);
					if (S.spec().turboBar > 0) { Line += FString::Printf(TEXT("   %.1f bar"), S.turboBar); }
					return Line;
				}, 18, Accent) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G)
				{
					const TCHAR* Ar[] = {TEXT("الضو طافي"), TEXT("ضو قصير"), TEXT("ضو طويل"), TEXT("ضو أوتوماتيك")};
					const TCHAR* En[] = {TEXT("Lights off"), TEXT("Low beam"), TEXT("High beam"), TEXT("Auto lights")};
					const int32 L = static_cast<int32>(G.Player->Lights);
					return FString::Printf(TEXT("Boost %d%%   "), FMath::RoundToInt(G.Player->Sim->arcade.charge * 100)) + G.T(Ar[L], En[L]);
				}, 13, Paper) ], FMargin(20, 12)) ]
		// Clock, car, money, top right
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(28)
		[ Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G) { return FString(UTF8_TO_TCHAR(G.Clock.text().c_str())); }, 26, Paper) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%s   %d CR"), UTF8_TO_TCHAR(G.Player->Sim->spec().name), G.Profile.credits); }, 14, Paper) ], FMargin(16, 8)) ]
		// Minimap, bottom left
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Label([](ADroubGameMode& G) { return G.Gps.active && !G.Race.roadClosed() ? FString::Printf(TEXT("GPS  %.2f km"), G.Gps.remaining / 1000) : FString(); }, 16, Route) ]
			+ SVerticalBox::Slot().AutoHeight()[ SNew(SDroubMap, InGame) ] ]
		// Race panel, top left
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(28)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.Race.roadClosed(); }))
			[ Panel(Label([](ADroubGameMode& G)
				{
					const int32 M = static_cast<int32>(G.Race.time) / 60;
					return FString::Printf(TEXT("%d / %d\n%d / %d  CP\n%d:%05.2f"), G.Race.position(0), static_cast<int32>(G.Race.racers.size()), G.Race.racers[0].gates, G.Race.total(), M, G.Race.time - M * 60);
				}, 24, Paper), FMargin(18, 10)) ] ]
		// Countdown, warnings, prompts
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 150, 0, 0)
		[ Label([](ADroubGameMode& G)
			{
				if (G.Race.phase == RaceSession::Phase::Countdown) { return FString::FromInt(FMath::Max(1, FMath::CeilToInt(G.Race.countdown))); }
				if (G.Race.phase == RaceSession::Phase::Running && G.Race.time < 1) { return FString(TEXT("GO!")); }
				if (G.Race.roadClosed() && G.Race.wrongWay) { return G.T(TEXT("الاتجاه غالط!"), TEXT("WRONG WAY")); }
				return FString();
			}, 72, Accent) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 120)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return !G.bMenu && !G.bMap && (G.ToastTime > 0 || !G.Player->Sim->engineOn || (G.bInZone && !G.Race.roadClosed())); }))
			[ Panel(Label([](ADroubGameMode& G)
				{
					if (G.bInZone && !G.Race.roadClosed() && G.ResultTime <= 0)
					{
						const EventInfo& E = kEvents[0];
						const auto Best = G.Profile.records.find(E.id);
						FString Card = G.T(UTF8_TO_TCHAR(E.nameAr), UTF8_TO_TCHAR(E.nameEn)) + FString::Printf(TEXT("\n%.1f km  •  %s  •  Stock\nSamir, Lina, Moh  •  %d CR"), G.District.sprint.length() / 1000, UTF8_TO_TCHAR(G.Weather.target.c_str()), E.reward);
						if (Best != G.Profile.records.end()) { Card += FString::Printf(TEXT("  •  Best %.2f s"), Best->second); }
						return Card + TEXT("\n") + (G.Player->Sim->speedKmh() < 5 ? G.T(TEXT("ابرك على E باش تدخل"), TEXT("Press E to enter")) : G.T(TEXT("احبس باش تدخل"), TEXT("Stop to enter")));
					}
					if (!G.Player->Sim->engineOn) { return G.T(TEXT("ابرك على I باش تشعل الموتور"), TEXT("Press I to start the engine")); }
					return G.Toast;
				}, 20, Paper), FMargin(26, 14)) ] ]
		// Full map
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(SBox).Visibility(WhenMenu([](ADroubGameMode& G) { return G.bMap && !G.bMenu; }))
			[ Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SDroubMap, InGame).Full(true) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ Button([](ADroubGameMode& G) { return TEXT("GPS: ") + G.T(UTF8_TO_TCHAR(kEvents[0].nameAr), UTF8_TO_TCHAR(kEvents[0].nameEn)); }, [](ADroubGameMode& G) { G.SetGpsTo(G.District.courtyardNode); }, FLinearColor(0.40f, 0.20f, 0.02f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[ Button([](ADroubGameMode& G) { return TEXT("GPS: ") + G.T(TEXT("الكراج"), TEXT("Garage")); }, [](ADroubGameMode& G) { G.SetGpsTo(G.District.garageNode); }, FLinearColor(0.03f, 0.12f, 0.35f)) ] ]
				+ SVerticalBox::Slot().AutoHeight()[ Label([](ADroubGameMode& G) { return G.T(TEXT("الخريطة للـ GPS برك، السباق تدخلو كي توصل ليه"), TEXT("The map only sets the GPS. Drive there to enter a race.")); }, 13, Paper) ], FMargin(18)) ] ]
		// Menu
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(SBox).Visibility(WhenMenu([](ADroubGameMode& G) { return G.bMenu; }))[ Panel(Menu, FMargin(50, 28)) ] ]
	];
}

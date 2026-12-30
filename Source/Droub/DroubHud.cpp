#include "DroubHud.h"
#include "DroubCar.h"
#include "DroubGameMode.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace droub;

namespace
{
	const FLinearColor Ink(0.01f, 0.012f, 0.016f, 0.78f), Accent(0.98f, 0.62f, 0.10f), Paper(0.93f, 0.93f, 0.90f), Route(0.10f, 0.85f, 0.45f), Dim(0.55f, 0.56f, 0.58f);
	const FLinearColor Slate(0.07f, 0.08f, 0.10f), Warm(0.40f, 0.20f, 0.02f), Green(0.05f, 0.35f, 0.18f), Off(0.03f, 0.03f, 0.035f);
	FSlateFontInfo HudFont(int32 Size, bool bBold = true) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }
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
	if (!G || !G->City || !G->Player || !G->Player->Sim) { return Layer; }
	const FVector2D Size(Geo.GetLocalSize());
	FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(), White(), ESlateDrawEffect::None, Ink);
	const Vec3 Me = G->PlayerPos();
	const double MyYaw = G->PlayerYaw();
	// Minimap: heading up. Full map: north up, the whole imported corridor.
	const double Scale = bFull ? FMath::Min(Size.X / 5800.0, Size.Y / 3300.0) : (G->OnFoot() ? 0.9 : 0.42);
	const Vec3 Centre = bFull ? Vec3{350, -100, 0} : Me;
	const double Turn = bFull ? 0 : -MyYaw - UE_HALF_PI;
	const double Cos = FMath::Cos(Turn), Sin = FMath::Sin(Turn), View = Size.X / Scale;
	const auto At = [&](const Vec3& P)
	{
		const double X = (P.x - Centre.x) * Scale, Y = (P.y - Centre.y) * Scale;
		return FVector2D(Size.X / 2 + X * Cos - Y * Sin, Size.Y / 2 + X * Sin + Y * Cos);
	};
	const auto Lines = [&](const TArray<FVector2D>& P, const FLinearColor& C, float Width, int32 On)
	{
		if (P.Num() > 1) { FSlateDrawElement::MakeLines(Out, On, Geo.ToPaintGeometry(), P, ESlateDrawEffect::None, C, true, Width); }
	};
	for (const algiers::Way& W : algiers::kWays)
	{
		if (bFull && W.cls == 11) { continue; }
		TArray<FVector2D> P;
		bool bNear = bFull;
		for (int32 i = 0; i < W.count; ++i)
		{
			const Vec3 V = AlgiersCity::node(algiers::kWayNodes[W.first + i]);
			bNear = bNear || len2(V - Me) < View;
			P.Add(At(V));
		}
		if (bNear) { Lines(P, W.cls < 2 ? FLinearColor(0.60f, 0.42f, 0.30f) : W.cls < 8 ? FLinearColor(0.55f, 0.55f, 0.50f) : FLinearColor(0.32f, 0.33f, 0.36f), bFull ? (W.cls < 4 ? 2.5f : 1.f) : FMath::Max(2.f, static_cast<float>(W.width * Scale)), Layer + 1); }
	}
	if (G->Gps.active)
	{
		TArray<FVector2D> Ahead;
		Ahead.Add(At(Me));
		const double Done = G->Gps.path.length() - G->Gps.remaining;
		for (size_t i = 0; i < G->Gps.path.pts.size(); ++i) { if (G->Gps.path.s[i] > Done) { Ahead.Add(At(G->Gps.path.pts[i])); } }
		Lines(Ahead, Route, 4.f, Layer + 2);
	}
	const auto Dot = [&](const Vec3& P, const FLinearColor& C, float R)
	{
		const FVector2D D = At(P);
		FSlateDrawElement::MakeBox(Out, Layer + 3, Geo.ToPaintGeometry(FVector2D(R * 2, R * 2), FSlateLayoutTransform(FVector2D(D.X - R, D.Y - R))), White(), ESlateDrawEffect::None, C);
	};
	for (const algiers::Place& P : algiers::kPlaces) { Dot({P.x / 100.0, P.y / 100.0, 0}, Accent, 5); }
	if (G->OnFoot()) { Dot(G->Player->Sim->pos, FLinearColor(0.2f, 0.5f, 1.f), 5); }  // the parked car
	const double K = 9 / Scale;
	const Vec3 F{std::cos(MyYaw), std::sin(MyYaw), 0}, R{-std::sin(MyYaw), std::cos(MyYaw), 0};
	TArray<FVector2D> Arrow;
	for (const Vec3& V : {Me + F * K, Me - F * (K * 0.7) + R * (K * 0.6), Me - F * (K * 0.3), Me - F * (K * 0.7) - R * (K * 0.6), Me + F * K}) { Arrow.Add(At(V)); }
	Lines(Arrow, FLinearColor::White, 3.f, Layer + 4);
	return Layer + 4;
}

void SDroubHud::Construct(const FArguments& Args, ADroubGameMode* InGame)
{
	Game = InGame;
	const TWeakObjectPtr<ADroubGameMode> W = Game;
	using FRead = TFunction<FString(ADroubGameMode&)>;
	using FTest = TFunction<bool(ADroubGameMode&)>;
	using FDo = TFunction<void(ADroubGameMode&)>;
	const auto Label = [W](FRead Read, int32 Size, FLinearColor Colour)
	{
		return SNew(STextBlock).Font(HudFont(Size)).ColorAndOpacity(Colour).ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.6f)).Justification(ETextJustify::Center)
			.Text_Lambda([W, Read]() { ADroubGameMode* G = W.Get(); return FText::FromString(G && G->Player && G->Player->Sim ? Read(*G) : FString()); });
	};
	const auto Both = [](const TCHAR* Ar, const TCHAR* En) -> FRead { return [Ar, En](ADroubGameMode& G) { return G.T(Ar, En); }; };
	const auto When = [W](FTest Test) { return TAttribute<EVisibility>::CreateLambda([W, Test]() { ADroubGameMode* G = W.Get(); return G && G->Player && Test(*G) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }); };
	const auto On = [W](EDroubPanel P) { return TAttribute<EVisibility>::CreateLambda([W, P]() { ADroubGameMode* G = W.Get(); return G && G->Player && G->Panel == P ? EVisibility::Visible : EVisibility::Collapsed; }); };
	const auto Button = [W, Label](FRead Read, FDo Do, FLinearColor Back, float Width = 460.f)
	{
		return SNew(SBox).Padding(FMargin(0, 4)).WidthOverride(Width)
			[ SNew(SButton).ButtonColorAndOpacity(Back).HAlign(HAlign_Center).ContentPadding(FMargin(14, 8))
				.OnClicked_Lambda([W, Do]() { if (ADroubGameMode* G = W.Get()) { Do(*G); } return FReply::Handled(); })
				[ Label(Read, 17, Paper) ] ];
	};
	const auto Panel = [](const TSharedRef<SWidget>& Content, const FMargin& Pad) { return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Ink).Padding(Pad)[ Content ]; };
	const auto Row = [](const TSharedRef<SVerticalBox>& To, const TSharedRef<SWidget>& Item) { To->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Item ]; };

	// ---- Safety message, shown until acknowledged
	const TSharedRef<SVerticalBox> Warning = SNew(SVerticalBox);
	Row(Warning, Label([](ADroubGameMode&) { return FString(TEXT("دروب DZ")); }, 40, Accent));
	Row(Warning, Label([](ADroubGameMode& G) { return G.T(TEXT("هذي غير لعبة. ما تديرش فالصح واش تدير هنا.\nفي الطريق احترم قانون المرور، اربط السانتورة\nوخمّم في سلامتك وسلامة الناس."), TEXT("This is only a game. Do not copy it on real roads.\nRespect the traffic law, wear your seat belt\nand think of your safety and everyone else's.")); }, 22, Paper));
	Row(Warning, Button(Both(TEXT("فهمت، نكمّل"), TEXT("Understood, continue")), [](ADroubGameMode& G) { G.AcceptWarning(); }, Warm));
	Row(Warning, Label([](ADroubGameMode&) { return FString(TEXT("Map data © OpenStreetMap contributors")); }, 11, Dim));

	// ---- Main menu
	const TSharedRef<SVerticalBox> Main = SNew(SVerticalBox);
	Row(Main, Label([](ADroubGameMode&) { return FString(TEXT("دروب DZ")); }, 44, Accent));
	Row(Main, Label([](ADroubGameMode& G) { return G.T(TEXT("من الحومة للقمّة"), TEXT("From the neighbourhood to the top")) + TEXT("   0.1.4"); }, 15, Paper));
	Row(Main, Button(Both(TEXT("كمّل من وين حبست"), TEXT("Continue")), [](ADroubGameMode& G) { G.Resume(); }, Warm));
	Row(Main, Button(Both(TEXT("طور المهمات"), TEXT("Missions")), [](ADroubGameMode& G) { G.PlayMode(true); }, Slate));
	Row(Main, Button(Both(TEXT("نخرج ندور"), TEXT("Free exploration")), [](ADroubGameMode& G) { G.PlayMode(false); }, Slate));
	Row(Main, Button(Both(TEXT("نحوس على خدمة"), TEXT("Work")), [](ADroubGameMode& G) { G.TakeWork(); }, Slate));
	Row(Main, Button(Both(TEXT("وين نروحو؟"), TEXT("Map")), [](ADroubGameMode& G) { G.Open(EDroubPanel::Map); }, Slate));
	Row(Main, Button(Both(TEXT("الوقت والطقس  •  الغرافيك"), TEXT("Time, weather and graphics")), [](ADroubGameMode& G) { G.Open(EDroubPanel::Settings); }, Slate));
	Row(Main, Button(Both(TEXT("متجر دروب DZ"), TEXT("Droub DZ store")), [](ADroubGameMode& G) { G.Open(EDroubPanel::Store); }, Slate));
	Row(Main, Button(Both(TEXT("الأونلاين — قريبًا"), TEXT("Online — coming soon")), [](ADroubGameMode&) {}, Off));
	Row(Main, Button(Both(TEXT("اخرج من اللعبة"), TEXT("Quit")), [](ADroubGameMode& G) { UKismetSystemLibrary::QuitGame(&G, nullptr, EQuitPreference::Quit, false); }, Slate));

	// ---- Settings
	const TSharedRef<SVerticalBox> Settings = SNew(SVerticalBox);
	Row(Settings, Label(Both(TEXT("الغرافيك"), TEXT("Graphics")), 24, Accent));
	for (int32 i = 0; i < 3; ++i)
	{
		Row(Settings, Button([i](ADroubGameMode& G) { return FString(G.Graphics.Active() == i ? TEXT("◆  ") : TEXT("")) + FDroubGraphics::Label(i); }, [i](ADroubGameMode& G) { G.Graphics.Preview(i); }, Slate));
	}
	Row(Settings, SNew(SBox).Visibility(TAttribute<EVisibility>::CreateLambda([W]() { ADroubGameMode* G = W.Get(); return G && G->Graphics.IsPending() ? EVisibility::Visible : EVisibility::Collapsed; }))
		[ Button([](ADroubGameMode& G) { return G.T(TEXT("نخليو هاد الإعدادات؟"), TEXT("Keep these settings?")) + FString::Printf(TEXT("  (%d)"), G.Graphics.SecondsLeft()); }, [](ADroubGameMode& G) { G.Graphics.Confirm(); }, Green) ]);
	Row(Settings, Button([](ADroubGameMode& G) { return G.T(TEXT("ورّي الـFPS من الفوق: "), TEXT("Show FPS: ")) + (G.bShowFps ? G.T(TEXT("إيه"), TEXT("on")) : G.T(TEXT("لالا"), TEXT("off"))); }, [](ADroubGameMode& G) { G.bShowFps = !G.bShowFps; }, Slate));
	Row(Settings, Button(Both(TEXT("بلاصة الـFPS"), TEXT("FPS position")), [](ADroubGameMode& G) { G.FpsCorner = (G.FpsCorner + 1) % 3; }, Slate));
	Row(Settings, Button([](ADroubGameMode& G) { return G.T(TEXT("ضبابية الحركة: "), TEXT("Motion blur: ")) + (G.Graphics.bMotionBlur ? G.T(TEXT("شاعلة"), TEXT("on")) : G.T(TEXT("طافية"), TEXT("off"))); }, [](ADroubGameMode& G) { G.Graphics.SetMotionBlur(!G.Graphics.bMotionBlur); }, Slate));
	Row(Settings, Button([](ADroubGameMode& G) { return G.T(TEXT("الكلافيي: "), TEXT("Keyboard: ")) + (G.bZqsd ? TEXT("ZQSD") : TEXT("WASD")); }, [](ADroubGameMode& G) { G.bZqsd = !G.bZqsd; }, Slate));
	Row(Settings, Button([](ADroubGameMode& G) { return G.T(TEXT("اقلب الشوفة: "), TEXT("Invert look: ")) + (G.bInvertLook ? G.T(TEXT("إيه"), TEXT("on")) : G.T(TEXT("لالا"), TEXT("off"))); }, [](ADroubGameMode& G) { G.bInvertLook = !G.bInvertLook; }, Slate));
	Row(Settings, Label([](ADroubGameMode& G) { return G.T(TEXT("الوقت والطقس  "), TEXT("Time and weather  ")) + UTF8_TO_TCHAR(G.Clock.text().c_str()); }, 20, Accent));
	Row(Settings, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ Button([](ADroubGameMode&) { return FString(TEXT("+15")); }, [](ADroubGameMode& G) { G.AdvanceTime(15); }, Slate, 110.f) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ Button([](ADroubGameMode&) { return FString(TEXT("12:00")); }, [](ADroubGameMode& G) { G.AdvanceTime(FMath::Fmod(2160.0 - G.Clock.minutes, 1440.0)); }, Slate, 110.f) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ Button([](ADroubGameMode&) { return FString(TEXT("18:15")); }, [](ADroubGameMode& G) { G.AdvanceTime(FMath::Fmod(2535.0 - G.Clock.minutes, 1440.0)); }, Slate, 110.f) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ Button([](ADroubGameMode&) { return FString(TEXT("00:00")); }, [](ADroubGameMode& G) { G.AdvanceTime(FMath::Fmod(2880.0 - G.Clock.minutes, 1440.0)); }, Slate, 110.f) ]);
	Row(Settings, Button([](ADroubGameMode& G) { return G.T(TEXT("الطقس: "), TEXT("Weather: ")) + UTF8_TO_TCHAR(G.Weather.target.c_str()); }, [](ADroubGameMode& G) { G.NextWeather(); }, Slate));
	Row(Settings, Button(Both(TEXT("English"), TEXT("العربية")), [](ADroubGameMode& G) { G.bArabic = !G.bArabic; }, Slate));
	Row(Settings, Button(Both(TEXT("ارجع"), TEXT("Back")), [](ADroubGameMode& G) { G.Open(EDroubPanel::Main); }, Warm));

	// ---- Store preview. Nothing here can charge anything.
	const TSharedRef<SVerticalBox> Store = SNew(SVerticalBox);
	Row(Store, Label([](ADroubGameMode&) { return FString(TEXT("متجر دروب DZ")); }, 32, Accent));
	for (const TCHAR* Name : {TEXT("ولايات جديدة — قريبًا"), TEXT("سيارات جديدة — قريبًا")})
	{
		Row(Store, Button([Name](ADroubGameMode&) { return FString(Name); }, [Name](ADroubGameMode& G) { G.StoreTitle = Name; G.Open(EDroubPanel::StoreItem); }, Slate));
	}
	Row(Store, Label([](ADroubGameMode&) { return FString(TEXT("الشراء مازال ما تفتحش. تقدر تشوف واش راه جاي وترجع تلعب.")); }, 15, Paper));
	Row(Store, Button([](ADroubGameMode&) { return FString(TEXT("رجوع للڨاراج")); }, [](ADroubGameMode& G) { G.Open(EDroubPanel::Main); }, Warm));
	const TSharedRef<SVerticalBox> Item = SNew(SVerticalBox);
	Row(Item, Label([](ADroubGameMode& G) { return G.StoreTitle; }, 28, Accent));
	const TSharedRef<SScrollBox> Soon = SNew(SScrollBox);
	for (const WilayaInfo& V : kWilayas)
	{
		if (V.playable) { continue; }
		const FString Line = FString(UTF8_TO_TCHAR(V.nameAr)) + TEXT("  —  قريبًا");
		Soon->AddSlot().HAlign(HAlign_Center)[ Label([Line](ADroubGameMode&) { return Line; }, 15, Dim) ];
	}
	Row(Item, SNew(SBox).HeightOverride(260.f).WidthOverride(460.f).Visibility(TAttribute<EVisibility>::CreateLambda([W]() { ADroubGameMode* G = W.Get(); return G && G->StoreTitle == TEXT("ولايات جديدة — قريبًا") ? EVisibility::Visible : EVisibility::Collapsed; }))[ Soon ]);
	Row(Item, Label([](ADroubGameMode&) { return FString(TEXT("طرق الدفع")); }, 20, Paper));
	for (const TCHAR* Name : {TEXT("PayPal — قريبًا"), TEXT("RedotPay — قريبًا"), TEXT("العملات الرقمية (Cryptocurrency) — قريبًا")})
	{
		Row(Item, Label([Name](ADroubGameMode&) { return FString(Name); }, 17, Dim));
	}
	Row(Item, Label([](ADroubGameMode&) { return FString(TEXT("الشراء مازال ما تفتحش. تقدر تشوف واش راه جاي وترجع تلعب.")); }, 15, Paper));
	Row(Item, Button([](ADroubGameMode&) { return FString(TEXT("رجوع للڨاراج")); }, [](ADroubGameMode& G) { G.Open(EDroubPanel::Main); }, Warm));

	// ---- Bakery
	const TSharedRef<SVerticalBox> Bakery = SNew(SVerticalBox);
	Row(Bakery, Label(Both(TEXT("كوشة خالتي زهرة  •  واش تحب تشري؟"), TEXT("Zohra's bakery")), 26, Accent));
	for (int32 i = 0; i < 4; ++i)
	{
		Row(Bakery, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ Button([](ADroubGameMode&) { return FString(TEXT("−")); }, [i](ADroubGameMode& G) { G.ChangeBasket(i, -1); }, Slate, 60.f) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 12)[ SNew(SBox).WidthOverride(330.f)[ Label([i](ADroubGameMode& G) { return FString(UTF8_TO_TCHAR(kBakeryGoods[i].nameAr)) + FString::Printf(TEXT("   %d DZD   ×%d"), kBakeryGoods[i].price, G.Basket[i]); }, 17, Paper) ] ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[ Button([](ADroubGameMode&) { return FString(TEXT("+")); }, [i](ADroubGameMode& G) { G.ChangeBasket(i, 1); }, Slate, 60.f) ]);
	}
	Row(Bakery, Label([](ADroubGameMode& G) { return G.T(TEXT("شحال الحساب؟  "), TEXT("Total  ")) + FString::Printf(TEXT("%d DZD"), G.BasketTotal()) + G.T(TEXT("   •   عندك "), TEXT("   •   You have ")) + FString::Printf(TEXT("%d DZD"), G.Profile.wallet.balance()); }, 18, Accent));
	Row(Bakery, Button(Both(TEXT("خلّص"), TEXT("Pay")), [](ADroubGameMode& G) { G.PayBasket(); }, Green));
	Row(Bakery, Button(Both(TEXT("بلاش، يعطيك الصحة"), TEXT("Leave")), [](ADroubGameMode& G) { G.Resume(); }, Slate));

	// ---- Garage
	const TSharedRef<SVerticalBox> Garage = SNew(SVerticalBox);
	Row(Garage, Label([](ADroubGameMode& G) { return G.T(TEXT("الڨاراج  •  عندك "), TEXT("Garage  •  You own ")) + FString::Printf(TEXT("%d"), static_cast<int32>(G.Profile.garage.size())) + G.T(TEXT(" من 20"), TEXT(" of 20")); }, 26, Accent));
	Row(Garage, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ Button([](ADroubGameMode&) { return FString(TEXT("◀")); }, [](ADroubGameMode& G) { G.ShownCar = (G.ShownCar + 19) % 20; }, Slate, 70.f) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(10, 8)[ SNew(SBox).WidthOverride(430.f)[ Label([](ADroubGameMode& G)
			{
				const VehicleSpec& V = kVehicles[G.ShownCar];
				return FString(UTF8_TO_TCHAR(V.nameAr)) + TEXT("   ") + UTF8_TO_TCHAR(V.name) + TEXT("\n") + UTF8_TO_TCHAR(V.roleAr);
			}, 20, Paper) ] ]
		+ SHorizontalBox::Slot().AutoWidth()[ Button([](ADroubGameMode&) { return FString(TEXT("▶")); }, [](ADroubGameMode& G) { G.ShownCar = (G.ShownCar + 1) % 20; }, Slate, 70.f) ]);
	Row(Garage, Label([](ADroubGameMode& G)
		{
			const VehicleSpec& V = kVehicles[G.ShownCar];
			const TCHAR* Drive = V.drive == Drive::FWD ? TEXT("FWD") : V.drive == Drive::RWD ? TEXT("RWD") : TEXT("AWD");
			FString S = FString::Printf(TEXT("%d  •  %s  •  %d kg  •  %d Nm  •  %s"), V.year, UTF8_TO_TCHAR(V.engine), FMath::RoundToInt(V.mass), FMath::RoundToInt(V.torque), Drive);
			const auto Mine = G.Profile.garage.find(V.code);
			if (Mine == G.Profile.garage.end()) { return S + FString::Printf(TEXT("\n%d DZD"), V.priceDzd) + G.T(TEXT("   •   مازال خاصّك "), TEXT("   •   still needed ")) + FString::Printf(TEXT("%d DZD"), FMath::Max(0, V.priceDzd - G.Profile.wallet.balance())); }
			return S + TEXT("\n") + UTF8_TO_TCHAR(G.Profile.plate(V.code).c_str()) + FString::Printf(TEXT("   •   %d km"), FMath::RoundToInt(Mine->second.km));
		}, 15, Paper));
	const auto Shown = [W](bool bOwned) { return TAttribute<EVisibility>::CreateLambda([W, bOwned]() { ADroubGameMode* G = W.Get(); return G && G->Profile.owns(kVehicles[G->ShownCar].code) == bOwned ? EVisibility::Visible : EVisibility::Collapsed; }); };
	Row(Garage, SNew(SBox).Visibility(Shown(false))[ Button(Both(TEXT("اشري بالدينار"), TEXT("Buy with dinars")), [](ADroubGameMode& G) { G.BuyShownCar(); }, Green) ]);
	Row(Garage, SNew(SBox).Visibility(Shown(true))[ SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Button(Both(TEXT("سوق هادي"), TEXT("Drive this one")), [](ADroubGameMode& G) { G.DriveShownCar(); }, Slate) ]
		+ SVerticalBox::Slot().AutoHeight()[ Button([](ADroubGameMode& G) { return G.T(TEXT("بيعها بـ "), TEXT("Sell for ")) + FString::Printf(TEXT("%d DZD"), G.Profile.resale(kVehicles[G.ShownCar].code)); }, [](ADroubGameMode& G) { G.SellShownCar(); }, Slate) ] ]);
	Row(Garage, Button(Both(TEXT("ارجع"), TEXT("Back")), [](ADroubGameMode& G) { G.Resume(); }, Warm));

	// ---- Map
	const TSharedRef<SHorizontalBox> Places = SNew(SHorizontalBox);
	for (const algiers::Place& P : algiers::kPlaces)
	{
		const char* Id = P.id;
		const FString Ar = UTF8_TO_TCHAR(P.ar), Fr = UTF8_TO_TCHAR(P.fr);
		Places->AddSlot().AutoWidth().Padding(4, 0)[ Button([Ar, Fr](ADroubGameMode& G) { return G.bArabic ? Ar : Fr; }, [Id](ADroubGameMode& G) { G.Resume(); G.GuideTo(Id); }, Slate, 215.f) ];
	}

	ChildSlot
	[
		SNew(SOverlay)
		// Speed, bottom right
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(28)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return !G.OnFoot(); }))[ Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(G.Player->Sim->speedKmh())); }, 40, Paper) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G)
				{
					const VehicleSim& S = *G.Player->Sim;
					const FString Gear = S.gear < 0 ? TEXT("R") : S.gear == 0 ? TEXT("N") : FString::FromInt(S.gear);
					const FString L = G.Player->Signals.lit(-1) ? TEXT("◀ ") : TEXT("   "), R = G.Player->Signals.lit(1) ? TEXT(" ▶") : TEXT("   ");
					return L + FString::Printf(TEXT("%s   %d RPM"), *Gear, FMath::RoundToInt(S.rpm / 50) * 50) + R;
				}, 18, Accent) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G)
				{
					const RoadHit H = G.City->nearest(G.Player->Sim->pos);
					const algiers::Way* Way = H.way >= 0 && H.off < 2 ? &algiers::kWays[H.way] : nullptr;
					return Way ? FString::Printf(TEXT("%d   "), Way->speed) + UTF8_TO_TCHAR(algiers::kNames[Way->name]) : FString();
				}, 13, Paper) ], FMargin(20, 12)) ] ]
		// Clock and money, top right
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(28)
		[ Panel(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G) { return FString(UTF8_TO_TCHAR(G.Clock.text().c_str())); }, 26, Paper) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%d DZD"), G.Profile.wallet.balance()); }, 16, Accent) ], FMargin(16, 8)) ]
		// Minimap, bottom left
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(28)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Label([](ADroubGameMode& G) { return G.Gps.active ? FString::Printf(TEXT("GPS  %.2f km"), G.Gps.remaining / 1000) : FString(); }, 16, Route) ]
			+ SVerticalBox::Slot().AutoHeight()[ SNew(SDroubMap, InGame) ] ]
		// Current task, top centre
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 60, 0, 0)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.Story() && G.Panel == EDroubPanel::None && G.Profile.bread.stage != BreadRun::Stage::Offered; }))
			[ Panel(Label([](ADroubGameMode& G) { return G.Objective(); }, 18, Paper), FMargin(20, 9)) ] ]
		// Messages and key hints
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 110)
		[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6)
			[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.ToastTime > 0 && G.Panel != EDroubPanel::Warning; }))[ Panel(Label([](ADroubGameMode& G) { return G.Toast; }, 20, Paper), FMargin(26, 12)) ] ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6)
			[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.Panel == EDroubPanel::None && !(G.Prompt() == TEXT("")); }))[ Panel(Label([](ADroubGameMode& G) { return G.Prompt(); }, 17, Accent), FMargin(18, 8)) ] ] ]
		// FPS, always above the world
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(16, 10, 0, 0)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.bShowFps && G.FpsCorner == 0; }))[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%d FPS  %.1f ms"), FMath::RoundToInt(G.Fps), G.FrameMs); }, 13, Route) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 10, 0, 0)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.bShowFps && G.FpsCorner == 1; }))[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%d FPS  %.1f ms"), FMath::RoundToInt(G.Fps), G.FrameMs); }, 13, Route) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 6, 28, 0)
		[ SNew(SBox).Visibility(When([](ADroubGameMode& G) { return G.bShowFps && G.FpsCorner == 2; }))[ Label([](ADroubGameMode& G) { return FString::Printf(TEXT("%d FPS  %.1f ms"), FMath::RoundToInt(G.Fps), G.FrameMs); }, 13, Route) ] ]
		// Panels
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::Warning))[ Panel(Warning, FMargin(60, 34)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::Main))[ Panel(Main, FMargin(50, 20)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::Settings))[ Panel(Settings, FMargin(50, 16)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::Store))[ Panel(Store, FMargin(50, 28)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::StoreItem))[ Panel(Item, FMargin(50, 22)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::Bakery))[ Panel(Bakery, FMargin(50, 24)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ SNew(SBox).Visibility(On(EDroubPanel::Garage))[ Panel(Garage, FMargin(40, 24)) ] ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(SBox).Visibility(On(EDroubPanel::Map))
			[ Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Both(TEXT("وين نروحو؟"), TEXT("Where to?")), 24, Accent) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SDroubMap, InGame).Full(true) ]
				+ SVerticalBox::Slot().AutoHeight()[ Places ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label(Both(TEXT("باقي الولايات — قريبًا"), TEXT("Other wilayas — coming soon")), 14, Dim) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Label([](ADroubGameMode&) { return FString(TEXT("© OpenStreetMap contributors")); }, 11, Dim) ], FMargin(18)) ] ]
	];
}

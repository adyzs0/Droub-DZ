#include "DroubGraphics.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

static const TCHAR* GSection = TEXT("Droub.Graphics");

const TCHAR* FDroubGraphics::Label(int32 Preset)
{
	static const TCHAR* Names[] = {TEXT("بيسي تع حاج عومار"), TEXT("لباس بيه"), TEXT("بيسي تاع ناسا")};
	return Names[FMath::Clamp(Preset, 0, 2)];
}

void FDroubGraphics::Load()
{
	bChosen = GConfig->GetInt(GSection, TEXT("Preset"), Saved, GGameUserSettingsIni);
	GConfig->GetBool(GSection, TEXT("MotionBlur"), bMotionBlur, GGameUserSettingsIni);
	Saved = FMath::Clamp(Saved, 0, 2);
	Apply(Saved);
}

void FDroubGraphics::Preview(int32 Preset)
{
	Pending = Preset;
	Timer = 15;
	Apply(Preset);
}

void FDroubGraphics::Confirm()
{
	if (Pending < 0) { return; }
	Saved = Pending;
	Pending = -1;
	bChosen = true;
	GConfig->SetInt(GSection, TEXT("Preset"), Saved, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	if (UGameUserSettings* S = GEngine->GetGameUserSettings()) { S->SaveSettings(); }
}

void FDroubGraphics::Revert()
{
	Pending = -1;
	Apply(Saved);
}

void FDroubGraphics::Tick(float RealDt)
{
	if (Pending >= 0 && (Timer -= RealDt) <= 0) { Revert(); }
}

void FDroubGraphics::SetMotionBlur(bool bOn)
{
	bMotionBlur = bOn;
	GConfig->SetBool(GSection, TEXT("MotionBlur"), bOn, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	Apply(Active());
}

void FDroubGraphics::Apply(int32 Preset) const
{
	if (UGameUserSettings* S = GEngine->GetGameUserSettings())
	{
		const FIntPoint Desktop = S->GetDesktopResolution();
		const FIntPoint Want = Preset == 0 ? FIntPoint(1280, 720) : Preset == 1 ? FIntPoint(1920, 1080) : Desktop;
		S->SetOverallScalabilityLevel(Preset == 0 ? 0 : Preset == 1 ? 2 : 4);
		S->SetScreenResolution(FIntPoint(FMath::Min(Want.X, Desktop.X), FMath::Min(Want.Y, Desktop.Y)));
		S->SetFullscreenMode(Preset == 2 ? EWindowMode::WindowedFullscreen : EWindowMode::Fullscreen);
		S->ApplySettings(false);
	}
	struct FVar { const TCHAR* Name; float Value[3]; };
	static const FVar Vars[] = {
		{TEXT("r.DynamicGlobalIlluminationMethod"), {0, 0, 1}},  // Lumen on the top preset only
		{TEXT("r.ReflectionMethod"), {0, 2, 1}},                 // none, screen space, Lumen
		{TEXT("r.AntiAliasingMethod"), {1, 4, 4}},               // FXAA, TSR, TSR
		{TEXT("r.ScreenPercentage"), {75, 85, 100}},
		{TEXT("r.VolumetricFog"), {0, 1, 1}},
		{TEXT("r.ContactShadows"), {0, 1, 1}},
		{TEXT("r.BloomQuality"), {1, 4, 5}},
		{TEXT("r.AmbientOcclusionLevels"), {0, 2, 3}},
		{TEXT("r.Shadow.DistanceScale"), {0.35f, 0.8f, 1.2f}},
		{TEXT("r.ViewDistanceScale"), {0.5f, 0.9f, 1.5f}},
		{TEXT("r.Streaming.PoolSize"), {400, 1500, 4000}},
		{TEXT("r.MotionBlurQuality"), {0, 3, 4}},
	};
	for (const FVar& V : Vars)
	{
		if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(V.Name))
		{
			const bool bBlurOff = !bMotionBlur && FCString::Strcmp(V.Name, TEXT("r.MotionBlurQuality")) == 0;
			C->Set(bBlurOff ? 0.f : V.Value[Preset], ECVF_SetByCode);
		}
	}
}

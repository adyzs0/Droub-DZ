#pragma once
#include "CoreMinimal.h"

/** The three one-click presets. They only touch rendering, never driving or race rules. */
class FDroubGraphics
{
public:
	/** Exact labels from the design document. */
	static const TCHAR* Label(int32 Preset);
	void Load();
	/** Applies now and starts the 15 second rollback timer. */
	void Preview(int32 Preset);
	void Confirm();
	void Revert();
	void Tick(float RealDt);
	bool IsPending() const { return Pending >= 0; }
	int32 SecondsLeft() const { return FMath::CeilToInt(Timer); }
	int32 Active() const { return Pending >= 0 ? Pending : Saved; }
	bool NeedsFirstChoice() const { return !bChosen; }
	bool bMotionBlur = true;
	void SetMotionBlur(bool bOn);

private:
	void Apply(int32 Preset) const;
	int32 Saved = 1;
	int32 Pending = -1;
	float Timer = 0;
	bool bChosen = false;
};

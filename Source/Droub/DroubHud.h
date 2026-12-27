#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class ADroubGameMode;

/** Draws the road graph, the GPS route and the cars. Used by the minimap and the full map. */
class SDroubMap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDroubMap) : _Full(false) {}
		SLATE_ARGUMENT(bool, Full)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, ADroubGameMode* InGame);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return bFull ? FVector2D(1000, 620) : FVector2D(230, 230); }

private:
	TWeakObjectPtr<ADroubGameMode> Game;
	bool bFull = false;
};

class SDroubHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDroubHud) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& Args, ADroubGameMode* InGame);

private:
	TWeakObjectPtr<ADroubGameMode> Game;
};

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class APlayerController;

/**
 * North-up map centred on the player, drawn from the city's minimap data: roads (the
 * background), sidewalk platforms, parks, building footprints, the edge of the playable area
 * and an arrow for the player's heading.
 */
class SAtlantaMinimap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAtlantaMinimap) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, OwningPlayer)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TWeakObjectPtr<APlayerController> OwningPlayer;

	/** Screen pixels per world centimetre: the map shows about 120 m across. */
	float PixelsPerCm = 0.02f;
};

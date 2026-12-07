#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/CoreStyle.h"

/**
 * The HUD's look in one place: warm monochrome, 1 px hairlines, small radii, and a single muted
 * red reserved for danger (low health). Fonts are the engine's default family, which ships
 * with every build.
 */
namespace AtlantaHUDStyle
{
	inline const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(11, 12, 14));
	inline const FLinearColor Bone = FLinearColor::FromSRGBColor(FColor(236, 232, 223));
	inline const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(140, 138, 132));
	inline const FLinearColor Hairline = FLinearColor::FromSRGBColor(FColor(46, 47, 52));
	inline const FLinearColor Danger = FLinearColor::FromSRGBColor(FColor(196, 84, 75));

	/** Below this health fraction the bar turns to the danger color. */
	inline constexpr float LowHealthFraction = 0.3f;

	inline const FSlateBrush* SolidBrush()
	{
		static const FSlateColorBrush Brush(FLinearColor::White);
		return &Brush;
	}

	/** Translucent card for anything drawn over the 3D scene. */
	inline const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(Ink.CopyWithNewOpacity(0.78f), 6.f, Hairline, 1.f);
		return &Brush;
	}

	/** A key cap, like a <kbd> element. */
	inline const FSlateBrush* KeyCapBrush()
	{
		static const FSlateRoundedBoxBrush Brush(Bone.CopyWithNewOpacity(0.08f), 4.f, Bone.CopyWithNewOpacity(0.35f), 1.f);
		return &Brush;
	}

	inline FSlateFontInfo Font(const ANSICHAR* Typeface, float Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Typeface, Size);
	}

	/** Small uppercase label with wide tracking. */
	inline FSlateFontInfo LabelFont(float Size = 10.f)
	{
		FSlateFontInfo LabelInfo = FCoreStyle::GetDefaultFontStyle("Bold", Size);
		LabelInfo.LetterSpacing = 140;
		return LabelInfo;
	}
}

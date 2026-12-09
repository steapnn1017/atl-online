#include "Widgets/SAtlantaMinimap.h"

#include "AtlantaCityLayout.h"
#include "AtlantaCitySubsystem.h"
#include "AtlantaHUDStyle.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"

void SAtlantaMinimap::Construct(const FArguments& InArgs)
{
	OwningPlayer = InArgs._OwningPlayer;
	SetClipping(EWidgetClipping::ClipToBounds);
}

FVector2D SAtlantaMinimap::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(240.0, 240.0);
}

int32 SAtlantaMinimap::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f MapSize = AllottedGeometry.GetLocalSize();
	const FVector2f MapCenter = MapSize * 0.5f;
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	const FSlateBrush* Brush = AtlantaHUDStyle::SolidBrush();

	// Roads are the background.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Brush, ESlateDrawEffect::None,
		FLinearColor::FromSRGBColor(FColor(18, 19, 22)) * Tint);

	const APlayerController* Controller = OwningPlayer.Get();
	const APawn* PlayerPawn = Controller ? Controller->GetPawn() : nullptr;
	const UAtlantaCitySubsystem* City = Controller ? UAtlantaCitySubsystem::Get(Controller) : nullptr;
	if (!PlayerPawn || !City || !City->IsCityBuilt())
	{
		return LayerId;
	}

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	// World +X is north (screen up) and +Y is east (screen right).
	const auto ToMap = [&](const FVector2D& WorldPoint)
	{
		return MapCenter + FVector2f(static_cast<float>((WorldPoint.Y - PlayerLocation.Y) * PixelsPerCm),
			static_cast<float>(-(WorldPoint.X - PlayerLocation.X) * PixelsPerCm));
	};

	const auto DrawArea = [&](const FBox2D& Area, const FLinearColor& AreaColor, int32 AreaLayer)
	{
		const FVector2f TopLeft = ToMap(FVector2D(Area.Max.X, Area.Min.Y));
		const FVector2f BottomRight = ToMap(FVector2D(Area.Min.X, Area.Max.Y));
		if (BottomRight.X < 0.f || BottomRight.Y < 0.f || TopLeft.X > MapSize.X || TopLeft.Y > MapSize.Y)
		{
			return;
		}
		FSlateDrawElement::MakeBox(OutDrawElements, AreaLayer,
			AllottedGeometry.ToPaintGeometry(BottomRight - TopLeft, FSlateLayoutTransform(TopLeft)),
			Brush, ESlateDrawEffect::None, AreaColor * Tint);
	};

	const FAtlantaMinimapData& Data = City->GetMinimapData();
	for (const FBox2D& Platform : Data.Platforms)
	{
		DrawArea(Platform, FLinearColor::FromSRGBColor(FColor(30, 31, 35)), LayerId + 1);
	}
	for (const FBox2D& Green : Data.Greens)
	{
		DrawArea(Green, FLinearColor::FromSRGBColor(FColor(31, 40, 33)), LayerId + 2);
	}
	for (const FBox2D& Building : Data.Buildings)
	{
		DrawArea(Building, FLinearColor::FromSRGBColor(FColor(52, 53, 59)), LayerId + 2);
	}

	// Edge of the playable area.
	const FBox2D& Bounds = Data.PlayableBounds;
	TArray<FVector2f> Edge;
	Edge.Add(ToMap(FVector2D(Bounds.Max.X, Bounds.Min.Y)));
	Edge.Add(ToMap(FVector2D(Bounds.Max.X, Bounds.Max.Y)));
	Edge.Add(ToMap(FVector2D(Bounds.Min.X, Bounds.Max.Y)));
	Edge.Add(ToMap(FVector2D(Bounds.Min.X, Bounds.Min.Y)));
	// Copy first: Add() may reallocate the array while holding a reference into it.
	const FVector2f EdgeStart = Edge[0];
	Edge.Add(EdgeStart);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 3, AllottedGeometry.ToPaintGeometry(), Edge,
		ESlateDrawEffect::None, AtlantaHUDStyle::Muted.CopyWithNewOpacity(0.7f) * Tint, true, 1.5f);

	// Player arrow, rotated clockwise by the pawn's yaw (0 = north).
	const float YawRadians = FMath::DegreesToRadians(static_cast<float>(PlayerPawn->GetActorRotation().Yaw));
	const float Cos = FMath::Cos(YawRadians);
	const float Sin = FMath::Sin(YawRadians);
	const auto Rotated = [&](float LocalX, float LocalY)
	{
		return MapCenter + FVector2f(LocalX * Cos - LocalY * Sin, LocalX * Sin + LocalY * Cos);
	};
	TArray<FVector2f> Arrow;
	Arrow.Add(Rotated(0.f, -8.f));
	Arrow.Add(Rotated(6.f, 7.f));
	Arrow.Add(Rotated(0.f, 3.f));
	Arrow.Add(Rotated(-6.f, 7.f));
	const FVector2f ArrowStart = Arrow[0];
	Arrow.Add(ArrowStart);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 4, AllottedGeometry.ToPaintGeometry(), Arrow,
		ESlateDrawEffect::None, AtlantaHUDStyle::Bone * Tint, true, 2.f);

	return LayerId + 4;
}

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;

/**
 * The always-on HUD: location and minimap (bottom left), health and movement state under the
 * map, the interaction prompt (bottom centre) and the death notice with the respawn countdown.
 *
 * Reads the game once per frame in Tick; the widgets only display the cached values.
 */
class SAtlantaHUDOverlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAtlantaHUDOverlay) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, OwningPlayer)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void ReadGameState();
	void Animate(float DeltaSeconds);

	TWeakObjectPtr<APlayerController> OwningPlayer;

	TSharedPtr<SWidget> PromptWidget;
	TSharedPtr<SWidget> DeathWidget;
	TSharedPtr<SWidget> ContractWidget;

	FText StreetText;
	FText DistrictText;
	FText ClockText;
	/** Minute of the day shown by ClockText; -1 until the first read. */
	int32 ClockMinute = -1;
	FText GaitText;
	FText PromptText;
	FText RespawnText;
	FText CashText;
	FText WantedText;
	FText ContractTitle;
	FText ContractStatusText;
	FText ContractDestination;
	FName CachedContractId = NAME_None;
	int32 CachedContractCooldownSeconds = -1;

	float HealthFraction = 1.f;
	/** Lags behind health after damage, showing how much was just lost. */
	float TrailFraction = 1.f;
	float TrailHoldSeconds = 0.f;

	bool bPromptVisible = false;
	float PromptAlpha = 0.f;
	bool bContractVisible = false;
	float ContractAlpha = 0.f;

	bool bDead = false;
	float DeathAlpha = 0.f;
};

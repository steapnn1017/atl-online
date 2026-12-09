#include "Widgets/SAtlantaHUDOverlay.h"

#include "AtlantaCitySubsystem.h"
#include "AtlantaCitySettings.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaHUDStyle.h"
#include "AtlantaInteractableComponent.h"
#include "AtlantaInteractorComponent.h"
#include "AtlantaPlayerController.h"
#include "Character/AtlantaCharacter.h"
#include "Character/AtlantaCharacterMovementComponent.h"
#include "Character/AtlantaHealthComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Vehicle/AtlantaDrivableVehicle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SAtlantaMinimap.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "AtlantaHUD"

namespace
{
	/** Thin health bar: track, the trail of recent damage, and the current health. */
	class SAtlantaHealthBar : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAtlantaHealthBar) {}
			SLATE_ATTRIBUTE(float, Fill)
			SLATE_ATTRIBUTE(float, Trail)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Fill = InArgs._Fill;
			Trail = InArgs._Trail;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D(160.0, 6.0);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FVector2f BarSize = AllottedGeometry.GetLocalSize();
			const float FillValue = FMath::Clamp(Fill.Get(), 0.f, 1.f);
			const float TrailValue = FMath::Clamp(Trail.Get(), FillValue, 1.f);
			const FLinearColor FillColor = FillValue <= AtlantaHUDStyle::LowHealthFraction ? AtlantaHUDStyle::Danger : AtlantaHUDStyle::Bone;
			const FLinearColor Opacity = InWidgetStyle.GetColorAndOpacityTint();

			const auto DrawSegment = [&](float Fraction, const FLinearColor& SegmentColor, int32 SegmentLayer)
			{
				if (Fraction > 0.f)
				{
					FSlateDrawElement::MakeBox(OutDrawElements, SegmentLayer,
						AllottedGeometry.ToPaintGeometry(FVector2f(BarSize.X * Fraction, BarSize.Y), FSlateLayoutTransform()),
						AtlantaHUDStyle::SolidBrush(), ESlateDrawEffect::None, SegmentColor * Opacity);
				}
			};
			DrawSegment(1.f, AtlantaHUDStyle::Hairline, LayerId);
			DrawSegment(TrailValue, AtlantaHUDStyle::Bone.CopyWithNewOpacity(0.35f), LayerId + 1);
			DrawSegment(FillValue, FillColor, LayerId + 2);
			return LayerId + 2;
		}

	private:
		TAttribute<float> Fill;
		TAttribute<float> Trail;
	};

	FText DescribeGait(EAtlantaGait Gait)
	{
		switch (Gait)
		{
		case EAtlantaGait::Walk:
			return LOCTEXT("GaitWalk", "WALK");
		case EAtlantaGait::Sprint:
			return LOCTEXT("GaitSprint", "SPRINT");
		case EAtlantaGait::Crouch:
			return LOCTEXT("GaitCrouch", "CROUCH");
		case EAtlantaGait::Airborne:
			return LOCTEXT("GaitAirborne", "AIR");
		case EAtlantaGait::Run:
		default:
			return LOCTEXT("GaitRun", "RUN");
		}
	}
}

void SAtlantaHUDOverlay::Construct(const FArguments& InArgs)
{
	OwningPlayer = InArgs._OwningPlayer;
	SetVisibility(EVisibility::HitTestInvisible);

	ChildSlot
	[
		SNew(SOverlay)

		// Death notice: a dark scrim with the respawn countdown.
		+ SOverlay::Slot()
		[
			SAssignNew(DeathWidget, SBorder)
			.BorderImage(AtlantaHUDStyle::SolidBrush())
			.BorderBackgroundColor(AtlantaHUDStyle::Ink.CopyWithNewOpacity(0.6f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Visibility_Lambda([this] { return DeathAlpha > 0.01f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("Down", "You are down"))
					.Font(AtlantaHUDStyle::Font("Bold", 34.f))
					.ColorAndOpacity(AtlantaHUDStyle::Bone)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this] { return RespawnText; })
					.Font(AtlantaHUDStyle::Font("Regular", 15.f))
					.ColorAndOpacity(AtlantaHUDStyle::Muted)
				]
			]
		]

		// Compact economy and wanted strip, aligned away from the location/minimap cluster.
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(32.f, 32.f, 32.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(AtlantaHUDStyle::PanelBrush())
			.Padding(FMargin(14.f, 9.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this] { return CashText; })
					.Font(AtlantaHUDStyle::Font("Mono", 15.f))
					.ColorAndOpacity(AtlantaHUDStyle::Bone)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(14.f, 0.f, 0.f, 0.f)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this] { return WantedText; })
					.Font(AtlantaHUDStyle::Font("Mono", 15.f))
					.ColorAndOpacity(AtlantaHUDStyle::Bone)
				]
			]
		]

		// Objective panel sits below the economy strip and only appears while a delivery is active.
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(32.f, 88.f, 32.f, 0.f)
		[
			SAssignNew(ContractWidget, SBorder)
			.BorderImage(AtlantaHUDStyle::PanelBrush())
			.Padding(FMargin(13.f, 10.f))
			.Visibility_Lambda([this] { return ContractAlpha > 0.01f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBox)
				.WidthOverride(248.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text_Lambda([this] { return ContractStatusText; })
						.Font(AtlantaHUDStyle::LabelFont(9.f))
						.ColorAndOpacity(AtlantaHUDStyle::Muted)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 5.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text_Lambda([this] { return ContractTitle; })
						.Font(AtlantaHUDStyle::Font("Bold", 14.f))
						.ColorAndOpacity(AtlantaHUDStyle::Bone)
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 4.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text_Lambda([this] { return ContractDestination; })
						.Font(AtlantaHUDStyle::Font("Regular", 11.f))
						.ColorAndOpacity(AtlantaHUDStyle::Muted)
						.AutoWrapText(true)
					]
				]
			]
		]

		// Bottom left: where you are, the map, then health and movement state.
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(32.f)
		[
			SNew(SBox)
			.WidthOverride(240.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([this] { return StreetText; })
					.Font(AtlantaHUDStyle::Font("Bold", 15.f))
					.ColorAndOpacity(AtlantaHUDStyle::Bone)
					.ShadowOffset(FVector2D(0.0, 1.0))
					.ShadowColorAndOpacity(AtlantaHUDStyle::Ink.CopyWithNewOpacity(0.6f))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 2.f, 0.f, 10.f)
				[
					// District on the left, the time of day on the right edge of the minimap column.
					// Mono digits keep the clock from shifting as the minutes change.
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(1.f)
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text_Lambda([this] { return DistrictText; })
						.Font(AtlantaHUDStyle::LabelFont())
						.ColorAndOpacity(AtlantaHUDStyle::Muted)
						.ShadowOffset(FVector2D(0.0, 1.0))
						.ShadowColorAndOpacity(AtlantaHUDStyle::Ink.CopyWithNewOpacity(0.6f))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text_Lambda([this] { return ClockText; })
						.Font(AtlantaHUDStyle::Font("Mono", 12.f))
						.ColorAndOpacity(AtlantaHUDStyle::Bone)
						.ShadowOffset(FVector2D(0.0, 1.0))
						.ShadowColorAndOpacity(AtlantaHUDStyle::Ink.CopyWithNewOpacity(0.6f))
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(AtlantaHUDStyle::PanelBrush())
					.Padding(1.f)
					[
						SNew(SBox)
						.HeightOverride(240.f)
						[
							SNew(SAtlantaMinimap)
							.OwningPlayer(OwningPlayer)
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(1.f)
					.VAlign(VAlign_Center)
					[
						SNew(SBox)
						.HeightOverride(6.f)
						[
							SNew(SAtlantaHealthBar)
							.Fill_Lambda([this] { return HealthFraction; })
							.Trail_Lambda([this] { return TrailFraction; })
						]
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(12.f, 0.f, 0.f, 0.f)
					[
						SNew(SBorder)
						.BorderImage(AtlantaHUDStyle::PanelBrush())
						.Padding(FMargin(8.f, 3.f))
						[
							SNew(STextBlock)
							.Text_Lambda([this] { return GaitText; })
							.Font(AtlantaHUDStyle::LabelFont(9.f))
							.ColorAndOpacity(AtlantaHUDStyle::Bone)
						]
					]
				]
			]
		]

		// Bottom centre: what pressing the interact key will do.
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 0.f, 140.f)
		[
			SAssignNew(PromptWidget, SBorder)
			.BorderImage(AtlantaHUDStyle::PanelBrush())
			.Padding(FMargin(8.f, 8.f, 14.f, 8.f))
			.Visibility_Lambda([this] { return PromptAlpha > 0.01f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(AtlantaHUDStyle::KeyCapBrush())
					.Padding(FMargin(8.f, 2.f))
					[
						SNew(STextBlock)
						.Text(LOCTEXT("InteractKey", "E"))
						.Font(AtlantaHUDStyle::Font("Mono", 13.f))
						.ColorAndOpacity(AtlantaHUDStyle::Bone)
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(10.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this] { return PromptText; })
					.Font(AtlantaHUDStyle::Font("Regular", 14.f))
					.ColorAndOpacity(AtlantaHUDStyle::Bone)
				]
			]
		]
	];

	PromptWidget->SetRenderOpacity(0.f);
	DeathWidget->SetRenderOpacity(0.f);
	ContractWidget->SetRenderOpacity(0.f);
}

void SAtlantaHUDOverlay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	ReadGameState();
	Animate(InDeltaTime);
}

void SAtlantaHUDOverlay::ReadGameState()
{
	APlayerController* Controller = OwningPlayer.Get();
	APawn* ControlledPawn = Controller ? Controller->GetPawn() : nullptr;
	// While driving, health and the rest still come from the (hidden) character in the driver's seat.
	const AAtlantaDrivableVehicle* DrivenVehicle = Cast<AAtlantaDrivableVehicle>(ControlledPawn);
	AAtlantaCharacter* PlayerCharacter = DrivenVehicle ? DrivenVehicle->GetDriver() : Cast<AAtlantaCharacter>(ControlledPawn);
	if (!PlayerCharacter)
	{
		bPromptVisible = false;
		bContractVisible = false;
		return;
	}
	bContractVisible = false;
	if (const AAtlantaEconomyPlayerState* Economy = Controller ? Cast<AAtlantaEconomyPlayerState>(Controller->PlayerState) : nullptr)
	{
		CashText = FText::FromString(FString::Printf(TEXT("$%lld"), Economy->GetCash()));
		const uint8 WantedStars = FMath::Min<uint8>(Economy->GetWantedLevel(), 5);
		FString WantedString;
		for (uint8 StarIndex = 0; StarIndex < 5; ++StarIndex)
		{
			WantedString.AppendChar(StarIndex < WantedStars ? TCHAR(0x2605) : TCHAR(0x2606));
		}
		WantedText = FText::FromString(WantedString);

		const FName ActiveContractId = Economy->GetActiveCriminalContractId();
		const int32 CooldownSeconds = Economy->GetCriminalContractCooldownRemainingSeconds();
		bContractVisible = !ActiveContractId.IsNone() || CooldownSeconds > 0;
		if (!ActiveContractId.IsNone())
		{
			ContractStatusText = LOCTEXT("ActiveContractLabel", "ACTIVE CONTRACT");
			CachedContractCooldownSeconds = -1;
			if (CachedContractId != ActiveContractId)
			{
				ContractTitle = LOCTEXT("UnknownActiveContract", "Delivery in progress");
				ContractDestination = LOCTEXT("UnknownContractDestination", "Reach the courier handoff");
				const UAtlantaCitySettings* CitySettings = GetDefault<UAtlantaCitySettings>();
				for (const FAtlantaCriminalContractDefinition& ContractDefinition : CitySettings->CriminalContracts)
				{
					if (ContractDefinition.ContractId == ActiveContractId)
					{
						ContractTitle = ContractDefinition.DisplayName;
						const UAtlantaCitySubsystem* ActiveCity = UAtlantaCitySubsystem::Get(Controller);
						const FAtlantaLocationInfo Destination = ActiveCity
							? ActiveCity->DescribeLocation(ContractDefinition.DropOffLocation)
							: FAtlantaLocationInfo();
						ContractDestination = FText::Format(LOCTEXT("ContractDestinationFormat", "HANDOFF  /  {0} · {1}"),
							Destination.Street, Destination.District);
						break;
					}
				}
				CachedContractId = ActiveContractId;
			}
		}
		else if (CooldownSeconds > 0)
		{
			ContractStatusText = LOCTEXT("ContractCooldownLabel", "COURIER NETWORK COOLDOWN");
			CachedContractId = NAME_None;
			if (CachedContractCooldownSeconds != CooldownSeconds)
			{
				ContractTitle = LOCTEXT("ContractCooldownTitle", "Let things cool down");
				const int32 MinutesRemaining = CooldownSeconds / 60;
				const int32 SecondsRemaining = CooldownSeconds % 60;
				ContractDestination = FText::Format(LOCTEXT("ContractCooldownTime", "NEXT RUN IN  {0}:{1}"),
					FText::AsNumber(MinutesRemaining), FText::FromString(FString::Printf(TEXT("%02d"), SecondsRemaining)));
				CachedContractCooldownSeconds = CooldownSeconds;
			}
		}
		else
		{
			CachedContractId = NAME_None;
			CachedContractCooldownSeconds = -1;
		}
	}

	const UAtlantaHealthComponent* Health = PlayerCharacter->GetHealthComponent();
	const float NewHealth = Health->GetHealthFraction();
	if (NewHealth < HealthFraction)
	{
		// Hold the trail for a moment so the size of the hit is readable, then let it catch up.
		TrailHoldSeconds = 0.4f;
	}
	HealthFraction = NewHealth;
	// Healing and respawning raise the trail with the bar; only losses leave a trail behind.
	TrailFraction = FMath::Max(TrailFraction, HealthFraction);

	bDead = Health->IsDead();
	if (DrivenVehicle)
	{
		// The gait chip doubles as the speedometer.
		const int32 SpeedKmh = FMath::RoundToInt(FMath::Abs(DrivenVehicle->GetSpeedKmh()));
		GaitText = FText::Format(LOCTEXT("SpeedKmh", "{0} KM/H"), FText::AsNumber(SpeedKmh));
	}
	else
	{
		GaitText = DescribeGait(PlayerCharacter->GetAtlantaMovement()->GetGait());
	}

	if (const UAtlantaCitySubsystem* City = UAtlantaCitySubsystem::Get(Controller))
	{
		if (City->IsCityBuilt())
		{
			const FAtlantaLocationInfo Location = City->DescribeLocation(ControlledPawn->GetActorLocation());
			StreetText = Location.Street;
			DistrictText = Location.District;
		}

		// Rebuild the text only when the displayed minute changes.
		const int32 MinuteOfDay = FMath::Clamp(FMath::FloorToInt(City->GetTimeOfDay() * 60.f), 0, 24 * 60 - 1);
		if (MinuteOfDay != ClockMinute)
		{
			ClockMinute = MinuteOfDay;
			ClockText = FText::FromString(FString::Printf(TEXT("%02d:%02d"), MinuteOfDay / 60, MinuteOfDay % 60));
		}
	}

	const AAtlantaPlayerController* AtlantaController = Cast<AAtlantaPlayerController>(Controller);
	const bool bMenuOpen = AtlantaController && AtlantaController->IsMenuOpen();
	if (DrivenVehicle)
	{
		// E gets out of the car, but only once it has nearly stopped.
		bPromptVisible = DrivenVehicle->IsSlowEnoughToExit() && !bDead && !bMenuOpen;
		PromptText = LOCTEXT("ExitVehicle", "Get out");
	}
	else
	{
		const UAtlantaInteractableComponent* Focused = PlayerCharacter->GetInteractor()->GetFocusedInteractable();
		bPromptVisible = Focused && Focused->IsInteractionEnabled() && !bDead && !bMenuOpen;
		if (bPromptVisible)
		{
			PromptText = Focused->GetPromptText();
		}
	}

	if (bDead)
	{
		const UWorld* World = Controller->GetWorld();
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		const double RespawnAt = PlayerCharacter->GetRespawnTime();
		if (GameState && RespawnAt > 0.0)
		{
			const int32 SecondsLeft = FMath::Max(0, FMath::CeilToInt(RespawnAt - GameState->GetServerWorldTimeSeconds()));
			RespawnText = FText::Format(LOCTEXT("RespawnIn", "Back on the street in {0}"), FText::AsNumber(SecondsLeft));
		}
		else
		{
			RespawnText = LOCTEXT("RespawnWaiting", "Waiting to respawn");
		}
	}
}

void SAtlantaHUDOverlay::Animate(float DeltaSeconds)
{
	if (TrailHoldSeconds > 0.f)
	{
		TrailHoldSeconds -= DeltaSeconds;
	}
	else
	{
		TrailFraction = FMath::FInterpTo(TrailFraction, HealthFraction, DeltaSeconds, 6.f);
	}

	// Exponential approach reads as a strong ease-out: the prompt arrives in about 150 ms and
	// leaves twice as fast; the death notice fades in over about 250 ms.
	PromptAlpha = FMath::FInterpTo(PromptAlpha, bPromptVisible ? 1.f : 0.f, DeltaSeconds, bPromptVisible ? 20.f : 40.f);
	DeathAlpha = FMath::FInterpTo(DeathAlpha, bDead ? 1.f : 0.f, DeltaSeconds, bDead ? 12.f : 40.f);
	ContractAlpha = FMath::FInterpTo(ContractAlpha, bContractVisible ? 1.f : 0.f, DeltaSeconds, bContractVisible ? 12.f : 20.f);

	PromptWidget->SetRenderOpacity(PromptAlpha);
	DeathWidget->SetRenderOpacity(DeathAlpha);
	ContractWidget->SetRenderOpacity(ContractAlpha);
}

#undef LOCTEXT_NAMESPACE

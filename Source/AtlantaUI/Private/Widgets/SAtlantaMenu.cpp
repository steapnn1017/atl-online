#include "Widgets/SAtlantaMenu.h"

#include "AtlantaHUDStyle.h"
#include "AtlantaPlayerController.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "AtlantaMenu"

namespace
{
	/** Hairline outline at rest, a faint bone fill on hover, a little more when pressed. */
	const FButtonStyle& AtlantaMenuButtonStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.f, AtlantaHUDStyle::Hairline, 1.f))
			.SetHovered(FSlateRoundedBoxBrush(AtlantaHUDStyle::Bone.CopyWithNewOpacity(0.08f), 4.f, AtlantaHUDStyle::Bone.CopyWithNewOpacity(0.4f), 1.f))
			.SetPressed(FSlateRoundedBoxBrush(AtlantaHUDStyle::Bone.CopyWithNewOpacity(0.14f), 4.f, AtlantaHUDStyle::Bone.CopyWithNewOpacity(0.5f), 1.f))
			.SetDisabled(FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.f, AtlantaHUDStyle::Hairline, 1.f))
			.SetNormalPadding(FMargin(0.f))
			.SetPressedPadding(FMargin(0.f));
		return Style;
	}
}

void SAtlantaMenu::Construct(const FArguments& InArgs)
{
	OwningPlayer = InArgs._OwningPlayer;

	TSharedRef<SVerticalBox> Controls = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.f, 0.f, 0.f, 14.f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ControlsTitle", "CONTROLS"))
			.Font(AtlantaHUDStyle::LabelFont())
			.ColorAndOpacity(AtlantaHUDStyle::Muted)
		];

	struct FControlLine
	{
		FText Action;
		TArray<FString> Keys;
		FText Gamepad;
	};
	const FControlLine ControlLines[] = {
		{ LOCTEXT("Move", "Move"), { TEXT("W"), TEXT("A"), TEXT("S"), TEXT("D") }, LOCTEXT("MovePad", "Left stick") },
		{ LOCTEXT("Look", "Look"), { TEXT("Mouse") }, LOCTEXT("LookPad", "Right stick") },
		{ LOCTEXT("Sprint", "Sprint (hold)"), { TEXT("Shift") }, LOCTEXT("SprintPad", "Left stick click") },
		{ LOCTEXT("Walk", "Walk (toggle)"), { TEXT("Caps Lock") }, LOCTEXT("WalkPad", "Tilt the stick") },
		{ LOCTEXT("Crouch", "Crouch (toggle)"), { TEXT("C"), TEXT("Ctrl") }, LOCTEXT("CrouchPad", "B") },
		{ LOCTEXT("Jump", "Jump"), { TEXT("Space") }, LOCTEXT("JumpPad", "A") },
		{ LOCTEXT("Interact", "Interact"), { TEXT("E") }, LOCTEXT("InteractPad", "X") },
		{ LOCTEXT("Menu", "Menu"), { TEXT("Esc"), TEXT("P") }, LOCTEXT("MenuPad", "Start") },
	};
	for (const FControlLine& Line : ControlLines)
	{
		Controls->AddSlot()
			.AutoHeight()
			.Padding(0.f, 0.f, 0.f, 8.f)
			[
				MakeControlRow(Line.Action, Line.Keys, Line.Gamepad)
			];
	}

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(AtlantaHUDStyle::SolidBrush())
			.BorderBackgroundColor(AtlantaHUDStyle::Ink.CopyWithNewOpacity(0.78f))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.Padding(96.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SBox)
				.WidthOverride(320.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(LOCTEXT("Project", "PROJECT ATLANTA"))
						.Font(AtlantaHUDStyle::LabelFont())
						.ColorAndOpacity(AtlantaHUDStyle::Muted)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 6.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("Title", "Menu"))
						.Font(AtlantaHUDStyle::Font("Bold", 40.f))
						.ColorAndOpacity(AtlantaHUDStyle::Bone)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 8.f, 0.f, 28.f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("Subtitle", "The city keeps moving while this is open."))
						.Font(AtlantaHUDStyle::Font("Regular", 13.f))
						.ColorAndOpacity(AtlantaHUDStyle::Muted)
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						MakeMenuButton(LOCTEXT("Resume", "Resume"), FOnClicked::CreateSP(this, &SAtlantaMenu::HandleResume), ResumeButton)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 8.f, 0.f, 0.f)
					[
						MakeMenuButton(LOCTEXT("Quit", "Quit to desktop"), FOnClicked::CreateSP(this, &SAtlantaMenu::HandleQuit), QuitButton)
					]
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(96.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(440.f)
				[
					Controls
				]
			]
		]
	];
}

TSharedRef<SWidget> SAtlantaMenu::GetInitialFocus() const
{
	return ResumeButton.ToSharedRef();
}

TSharedRef<SWidget> SAtlantaMenu::MakeMenuButton(const FText& Label, FOnClicked OnClicked, TSharedPtr<SButton>& OutButton)
{
	TSharedPtr<STextBlock> LabelText;
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&AtlantaMenuButtonStyle())
		.OnClicked(OnClicked)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(16.f, 12.f))
		[
			SAssignNew(LabelText, STextBlock)
			.Text(Label)
			.Font(AtlantaHUDStyle::Font("Regular", 15.f))
		];

	// Press feedback: a slight scale-down while held. Focus (gamepad / keyboard) and hover
	// brighten the label; the engine also draws its focus outline.
	const TWeakPtr<SButton> WeakButton = Button;
	Button->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	Button->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([WeakButton]() -> TOptional<FSlateRenderTransform>
	{
		const TSharedPtr<SButton> PinnedButton = WeakButton.Pin();
		if (PinnedButton && PinnedButton->IsPressed())
		{
			return FSlateRenderTransform(FScale2f(0.97f));
		}
		return TOptional<FSlateRenderTransform>();
	}));
	LabelText->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([WeakButton]()
	{
		const TSharedPtr<SButton> PinnedButton = WeakButton.Pin();
		const bool bActive = PinnedButton && (PinnedButton->IsHovered() || PinnedButton->HasKeyboardFocus());
		return FSlateColor(bActive ? AtlantaHUDStyle::Bone : AtlantaHUDStyle::Bone.CopyWithNewOpacity(0.75f));
	}));

	OutButton = Button;
	return SNew(SBox)
		.HeightOverride(46.f)
		[
			Button
		];
}

TSharedRef<SWidget> SAtlantaMenu::MakeControlRow(const FText& Action, const TArray<FString>& Keys, const FText& GamepadText)
{
	TSharedRef<SHorizontalBox> KeyCaps = SNew(SHorizontalBox);
	for (const FString& Key : Keys)
	{
		KeyCaps->AddSlot()
			.AutoWidth()
			.Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SBorder)
				.BorderImage(AtlantaHUDStyle::KeyCapBrush())
				.Padding(FMargin(7.f, 2.f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(Key))
					.Font(AtlantaHUDStyle::Font("Mono", 11.f))
					.ColorAndOpacity(AtlantaHUDStyle::Bone)
				]
			];
	}

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.FillWidth(0.38f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(Action)
			.Font(AtlantaHUDStyle::Font("Regular", 13.f))
			.ColorAndOpacity(AtlantaHUDStyle::Bone)
		]
		+ SHorizontalBox::Slot()
		.FillWidth(0.34f)
		.VAlign(VAlign_Center)
		[
			KeyCaps
		]
		+ SHorizontalBox::Slot()
		.FillWidth(0.28f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(GamepadText)
			.Font(AtlantaHUDStyle::Font("Regular", 12.f))
			.ColorAndOpacity(AtlantaHUDStyle::Muted)
		];
}

FReply SAtlantaMenu::HandleResume()
{
	if (AAtlantaPlayerController* Controller = OwningPlayer.Get())
	{
		Controller->SetMenuOpen(false);
	}
	return FReply::Handled();
}

FReply SAtlantaMenu::HandleQuit()
{
	if (AAtlantaPlayerController* Controller = OwningPlayer.Get())
	{
		Controller->QuitToDesktop();
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE

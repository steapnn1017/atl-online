#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Widgets/SCompoundWidget.h"

class AAtlantaPlayerController;
class SButton;

/**
 * The in-game menu: Resume and Quit to desktop, next to the full list of controls.
 * The world keeps running behind it (the session is shared with other players).
 */
class SAtlantaMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAtlantaMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAtlantaPlayerController>, OwningPlayer)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** The widget that takes keyboard / gamepad focus when the menu opens. */
	TSharedRef<SWidget> GetInitialFocus() const;

private:
	TSharedRef<SWidget> MakeMenuButton(const FText& Label, FOnClicked OnClicked, TSharedPtr<SButton>& OutButton);
	TSharedRef<SWidget> MakeControlRow(const FText& Action, const TArray<FString>& Keys, const FText& GamepadText);

	FReply HandleResume();
	FReply HandleQuit();

	TWeakObjectPtr<AAtlantaPlayerController> OwningPlayer;
	TSharedPtr<SButton> ResumeButton;
	TSharedPtr<SButton> QuitButton;
};

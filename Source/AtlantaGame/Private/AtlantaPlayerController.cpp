#include "AtlantaPlayerController.h"

#include "AtlantaGameLog.h"
#include "Character/AtlantaCharacter.h"
#include "Character/AtlantaHealthComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Input/AtlantaInputSubsystem.h"
#include "Kismet/KismetSystemLibrary.h"

void AAtlantaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UAtlantaInputSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UAtlantaInputSubsystem>(GetLocalPlayer());
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!InputSubsystem || !EnhancedInput)
	{
		UE_LOG(LogAtlantaGame, Error, TEXT("%s: Enhanced Input is not available, the menu cannot be opened. Check Config/DefaultInput.ini."), *GetName());
		return;
	}

	InputSubsystem->ApplyDefaultMappings();
	EnhancedInput->BindAction(InputSubsystem->GetMenuAction(), ETriggerEvent::Started, this, &AAtlantaPlayerController::ToggleMenu);
}

void AAtlantaPlayerController::ToggleMenu()
{
	SetMenuOpen(!bMenuOpen);
}

void AAtlantaPlayerController::SetMenuOpen(bool bOpen)
{
	if (bMenuOpen == bOpen || !IsLocalController())
	{
		return;
	}
	bMenuOpen = bOpen;

	if (bOpen)
	{
		if (AAtlantaCharacter* AtlantaCharacter = GetPawn<AAtlantaCharacter>())
		{
			AtlantaCharacter->ReleaseHeldActions();
		}

		// Game and UI: the menu key still reaches Enhanced Input, so the same key closes the menu.
		FInputModeGameAndUI MenuInputMode;
		MenuInputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		MenuInputMode.SetHideCursorDuringCapture(false);
		SetInputMode(MenuInputMode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
	SetShowMouseCursor(bOpen);

	OnMenuStateChanged.Broadcast(bOpen);
}

void AAtlantaPlayerController::QuitToDesktop()
{
	UKismetSystemLibrary::QuitGame(GetWorld(), this, EQuitPreference::Quit, false);
}

void AAtlantaPlayerController::AtlantaHurtSelf(float Amount)
{
#if UE_BUILD_SHIPPING
	(void)Amount;
#else
	ServerHurtSelf(Amount);
#endif
}

void AAtlantaPlayerController::ServerHurtSelf_Implementation(float Amount)
{
#if UE_BUILD_SHIPPING
	(void)Amount;
#else
	// A development cheat, still checked like any request: finite, positive, bounded, and only
	// ever applied to the caller's own character.
	if (!FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return;
	}
	if (AAtlantaCharacter* AtlantaCharacter = GetPawn<AAtlantaCharacter>())
	{
		AtlantaCharacter->GetHealthComponent()->ApplyDamage(FMath::Min(Amount, 1000.f), nullptr);
	}
#endif
}

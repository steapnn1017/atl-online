#include "AtlantaPlayerController.h"

#include "AtlantaCitySubsystem.h"
#include "AtlantaGameLog.h"
#include "Character/AtlantaCharacter.h"
#include "Character/AtlantaHealthComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "Input/AtlantaInputSubsystem.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Vehicle/AtlantaDrivableVehicle.h"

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

void AAtlantaPlayerController::PawnLeavingGame()
{
	AAtlantaDrivableVehicle* DrivenVehicle = GetPawn<AAtlantaDrivableVehicle>();
	if (!DrivenVehicle)
	{
		Super::PawnLeavingGame();
		return;
	}

	// The base class would destroy the pawn, which here is the car; keep the car and remove the driver.
	AAtlantaCharacter* LeftCharacter = DrivenVehicle->RemoveDriverForLogout();
	UnPossess();
	if (LeftCharacter)
	{
		LeftCharacter->Destroy();
	}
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
		else if (AAtlantaDrivableVehicle* DrivenVehicle = GetPawn<AAtlantaDrivableVehicle>())
		{
			DrivenVehicle->ReleaseHeldInput();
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

void AAtlantaPlayerController::AtlantaSetTime(float Hours)
{
#if UE_BUILD_SHIPPING
	(void)Hours;
#else
	ServerSetTime(Hours);
#endif
}

void AAtlantaPlayerController::ServerSetTime_Implementation(float Hours)
{
#if UE_BUILD_SHIPPING
	(void)Hours;
#else
	// AllowCheats is non-const in the engine API.
	AGameModeBase* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr;
	if (!GameMode || !GameMode->AllowCheats(this))
	{
		UE_LOG(LogAtlantaGame, Warning, TEXT("%s asked to set the time of day; cheats are not allowed on this server."), *GetNameSafe(this));
		return;
	}
	if (!FMath::IsFinite(Hours) || Hours < 0.f || Hours > 24.f)
	{
		return;
	}
	if (UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this))
	{
		CitySubsystem->SetTimeOfDay(Hours);
	}
#endif
}

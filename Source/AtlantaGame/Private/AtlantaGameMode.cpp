#include "AtlantaGameMode.h"

#include "Online/AtlantaBackendSubsystem.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaCitySubsystem.h"
#include "AtlantaGameLog.h"
#include "AtlantaGameSettings.h"
#include "AtlantaPlayerController.h"
#include "Character/AtlantaCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"

AAtlantaGameMode::AAtlantaGameMode()
{
	DefaultPawnClass = AAtlantaCharacter::StaticClass();
	PlayerControllerClass = AAtlantaPlayerController::StaticClass();
	PlayerStateClass = AAtlantaEconomyPlayerState::StaticClass();
}

void AAtlantaGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// The city, including its player starts, has to exist before the first player asks for a spot.
	if (UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this))
	{
		CitySubsystem->EnsureCityBuilt();
	}

	const UAtlantaGameSettings* Settings = GetDefault<UAtlantaGameSettings>();
	if (UClass* ConfiguredHUD = Settings->HUDClass.LoadSynchronous())
	{
		HUDClass = ConfiguredHUD;
	}
	else
	{
		UE_LOG(LogAtlantaGame, Warning, TEXT("HUD class '%s' from the Atlanta Game settings could not be loaded; players get the engine's empty HUD."),
			*Settings->HUDClass.ToString());
	}
	GetWorldTimerManager().SetTimer(ProfileSaveTimer, this, &AAtlantaGameMode::SaveAllPlayerProfiles, 60.f, true);
}

void AAtlantaGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	AAtlantaEconomyPlayerState* EconomyState = NewPlayer ? Cast<AAtlantaEconomyPlayerState>(NewPlayer->PlayerState) : nullptr;
	UGameInstance* ActiveGameInstance = GetGameInstance();
	UAtlantaBackendSubsystem* Backend = ActiveGameInstance ? ActiveGameInstance->GetSubsystem<UAtlantaBackendSubsystem>() : nullptr;
	if (EconomyState && Backend)
	{
		Backend->LoadPlayerProfile(EconomyState);
	}
}

void AAtlantaGameMode::Logout(AController* Exiting)
{
	APlayerController* ExitingPlayer = Cast<APlayerController>(Exiting);
	AAtlantaEconomyPlayerState* EconomyState = ExitingPlayer ? Cast<AAtlantaEconomyPlayerState>(ExitingPlayer->PlayerState) : nullptr;
	UGameInstance* ActiveGameInstance = GetGameInstance();
	if (UAtlantaBackendSubsystem* Backend = ActiveGameInstance ? ActiveGameInstance->GetSubsystem<UAtlantaBackendSubsystem>() : nullptr)
	{
		Backend->SavePlayerProfile(EconomyState);
	}
	Super::Logout(Exiting);
}

void AAtlantaGameMode::SaveAllPlayerProfiles()
{
	UWorld* CurrentWorld = GetWorld();
	AGameStateBase* ActiveGameState = CurrentWorld ? CurrentWorld->GetGameState() : nullptr;
	UGameInstance* ActiveGameInstance = GetGameInstance();
	UAtlantaBackendSubsystem* Backend = ActiveGameInstance ? ActiveGameInstance->GetSubsystem<UAtlantaBackendSubsystem>() : nullptr;
	if (!ActiveGameState || !Backend)
	{
		return;
	}
	for (APlayerState* PlayerState : ActiveGameState->PlayerArray)
	{
		AAtlantaEconomyPlayerState* EconomyState = Cast<AAtlantaEconomyPlayerState>(PlayerState);
		if (EconomyState && !EconomyState->IsEconomyReady() && !EconomyState->IsPersistentProfileLoaded())
		{
			Backend->LoadPlayerProfile(EconomyState);
		}
		else
		{
			Backend->SavePlayerProfile(EconomyState);
		}
	}
}

void AAtlantaGameMode::HandleCharacterDied(AAtlantaCharacter* DeadCharacter)
{
	AController* DeadController = DeadCharacter ? DeadCharacter->GetController() : nullptr;
	if (!DeadController)
	{
		return;
	}

	const float Delay = FMath::Max(RespawnDelay, 0.1f);
	DeadCharacter->SetRespawnTime(GetWorld()->GetTimeSeconds() + Delay);

	FTimerHandle RespawnTimer;
	GetWorldTimerManager().SetTimer(RespawnTimer,
		FTimerDelegate::CreateUObject(this, &AAtlantaGameMode::RespawnPlayer, TWeakObjectPtr<AController>(DeadController)), Delay, false);
}

void AAtlantaGameMode::RespawnPlayer(TWeakObjectPtr<AController> WeakController)
{
	// The player may have left in the meantime.
	AController* DeadController = WeakController.Get();
	if (!DeadController)
	{
		return;
	}

	if (APawn* OldPawn = DeadController->GetPawn())
	{
		DeadController->UnPossess();
		if (CorpseLifeSpan > 0.f)
		{
			OldPawn->SetLifeSpan(CorpseLifeSpan);
		}
		else
		{
			OldPawn->Destroy();
		}
	}

	RestartPlayer(DeadController);
}

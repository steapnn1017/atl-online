#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "AtlantaGameMode.generated.h"

class AAtlantaCharacter;
class AController;
class APlayerController;

/**
 * Server rules of the sandbox: builds the city before anyone joins, gives every player an
 * AAtlantaCharacter at one of the district's player starts, and respawns players after death.
 */
UCLASS()
class ATLANTAGAME_API AAtlantaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAtlantaGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** Called on the server by a character when it dies; schedules its player's respawn. */
	void HandleCharacterDied(AAtlantaCharacter* DeadCharacter);

private:
	void RespawnPlayer(TWeakObjectPtr<AController> WeakController);
	void SaveAllPlayerProfiles();
	FTimerHandle ProfileSaveTimer;

	UPROPERTY(EditDefaultsOnly, Category = "Respawn", meta = (ClampMin = "0.1", Units = "s"))
	float RespawnDelay = 5.f;

	/** How long a body stays in the world after its player respawned; 0 removes it at once. */
	UPROPERTY(EditDefaultsOnly, Category = "Respawn", meta = (ClampMin = "0", Units = "s"))
	float CorpseLifeSpan = 20.f;
};

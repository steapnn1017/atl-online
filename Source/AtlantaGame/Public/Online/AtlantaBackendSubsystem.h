#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AtlantaBackendSubsystem.generated.h"

class AAtlantaEconomyPlayerState;

/** Server-only HTTP bridge to the private AtlantaBackend profile service. */
UCLASS()
class ATLANTAGAME_API UAtlantaBackendSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void LoadPlayerProfile(AAtlantaEconomyPlayerState* PlayerState);
	void SavePlayerProfile(AAtlantaEconomyPlayerState* PlayerState);

private:
	bool GetServerConfiguration(FString& OutBaseUrl, FString& OutServiceToken) const;
	bool IsValidAccountId(const FString& AccountId) const;
};

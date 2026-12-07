#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AtlantaCityLayout.h"
#include "AtlantaCitySubsystem.generated.h"

class AAtlantaCityActor;
class AAtlantaSkyRig;

/**
 * Generates the playable district at runtime on the maps listed in UAtlantaCitySettings.
 *
 * Every machine builds the same geometry locally from the same layout (deterministic, nothing
 * replicated). Only the server spawns gameplay actors (doors, player starts); those replicate
 * to clients as usual. The server builds during AGameModeBase::InitGame so player starts exist
 * before anyone logs in; clients build when their world begins play.
 */
UCLASS()
class ATLANTAWORLD_API UAtlantaCitySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UAtlantaCitySubsystem* Get(const UObject* WorldContextObject);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Builds the city if this map is configured for it. Safe to call more than once. */
	void EnsureCityBuilt();

	bool IsCityBuilt() const { return bCityBuilt; }
	bool IsGeneratedCityMap() const;

	const FAtlantaCityLayout& GetLayout() const { return CityLayout; }
	const FAtlantaMinimapData& GetMinimapData() const { return MinimapData; }

	/** Street and district for the HUD; empty when no city was generated. */
	FAtlantaLocationInfo DescribeLocation(const FVector& WorldLocation) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SpawnPlayerStarts(UWorld& TargetWorld) const;
	void SpawnSkyRig(UWorld& TargetWorld);

	FAtlantaCityLayout CityLayout;
	FAtlantaMinimapData MinimapData;
	bool bCityBuilt = false;

	UPROPERTY(Transient)
	TObjectPtr<AAtlantaCityActor> CityActor;

	UPROPERTY(Transient)
	TObjectPtr<AAtlantaSkyRig> SkyRig;
};

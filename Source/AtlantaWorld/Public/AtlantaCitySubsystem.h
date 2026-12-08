#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AtlantaCityLayout.h"
#include "AtlantaCitySubsystem.generated.h"

class AAtlantaCityActor;
class AAtlantaSkyRig;
class AAtlantaWorldClock;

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

	/** The generated city geometry; null until the city is built. */
	AAtlantaCityActor* GetCityActor() const { return CityActor; }

	/** Street and district for the HUD; empty when no city was generated. */
	FAtlantaLocationInfo DescribeLocation(const FVector& WorldLocation) const;

	/**
	 * Time of day in hours [0, 24). Before the replicated clock reaches a client this evaluates
	 * the configured start time and day length, which is what the server's clock starts from.
	 */
	float GetTimeOfDay() const;

	/** Server: changes the time of day for everyone (development command, later gameplay). */
	void SetTimeOfDay(float Hours);

	/** Called by the clock actor when it begins play, on the server and on every client. */
	void RegisterClock(AAtlantaWorldClock* InClock);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SpawnPlayerStarts(UWorld& TargetWorld) const;
	void SpawnSkyRig(UWorld& TargetWorld);
	void SpawnClock(UWorld& TargetWorld);
	void SpawnLifestyleVendors(UWorld& TargetWorld) const;
	void SpawnCriminalContractPoints(UWorld& TargetWorld) const;

	FAtlantaCityLayout CityLayout;
	FAtlantaMinimapData MinimapData;
	bool bCityBuilt = false;

	UPROPERTY(Transient)
	TObjectPtr<AAtlantaCityActor> CityActor;

	UPROPERTY(Transient)
	TObjectPtr<AAtlantaSkyRig> SkyRig;

	/** Replicated actor; weak because the network layer owns its lifetime on clients. */
	TWeakObjectPtr<AAtlantaWorldClock> Clock;
};

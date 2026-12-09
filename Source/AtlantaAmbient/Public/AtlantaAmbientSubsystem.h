#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AtlantaAmbientSubsystem.generated.h"

struct FAtlantaCityLayout;

/**
 * Fills the generated district with ambient life when the world begins play.
 *
 * Runs on the server only (standalone, listen or dedicated). Cars and pedestrians are replicated
 * actors, so clients receive them like any other actor and never spawn their own. Counts and
 * switches come from UAtlantaAmbientSettings. Placement is seeded from the layout seed, so the
 * same district starts the same way every time.
 */
UCLASS()
class ATLANTAAMBIENT_API UAtlantaAmbientSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	int32 GetSpawnedVehicleCount() const { return SpawnedVehicles; }
	int32 GetSpawnedPedestrianCount() const { return SpawnedPedestrians; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SpawnTraffic(UWorld& TargetWorld, const FAtlantaCityLayout& CityLayout, int32 Count, float CruiseSpeed);
	void SpawnPedestrians(UWorld& TargetWorld, const FAtlantaCityLayout& CityLayout, int32 Count);

	int32 SpawnedVehicles = 0;
	int32 SpawnedPedestrians = 0;
};

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AtlantaAmbientSettings.generated.h"

/**
 * Project Settings > Game > Atlanta Ambient. Stored in Config/DefaultGame.ini.
 * Read by the server when the generated city begins play; clients only see what it spawns.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Atlanta Ambient"))
class ATLANTAAMBIENT_API UAtlantaAmbientSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UAtlantaAmbientSettings();

	UPROPERTY(Config, EditAnywhere, Category = "Traffic")
	bool bSpawnTraffic = true;

	/** Cars driving the district. Each starts on its own lane of a different street segment. */
	UPROPERTY(Config, EditAnywhere, Category = "Traffic", meta = (ClampMin = "0", ClampMax = "64", EditCondition = "bSpawnTraffic"))
	int32 TrafficVehicleCount = 20;

	/** Cruising speed on a free street, cm/s (1100 is about 40 km/h). Turns are taken slower. */
	UPROPERTY(Config, EditAnywhere, Category = "Traffic", meta = (ClampMin = "300", ClampMax = "2000", EditCondition = "bSpawnTraffic"))
	float TrafficCruiseSpeed = 1100.f;

	UPROPERTY(Config, EditAnywhere, Category = "Pedestrians")
	bool bSpawnPedestrians = true;

	/** People walking the sidewalks and crossing at the crosswalks. */
	UPROPERTY(Config, EditAnywhere, Category = "Pedestrians", meta = (ClampMin = "0", ClampMax = "96", EditCondition = "bSpawnPedestrians"))
	int32 PedestrianCount = 28;
};

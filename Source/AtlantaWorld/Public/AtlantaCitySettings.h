#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "AtlantaCitySettings.generated.h"

class UMaterialInterface;

/** Project Settings > Game > Atlanta City. Stored in Config/DefaultGame.ini. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Atlanta City"))
class ATLANTAWORLD_API UAtlantaCitySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UAtlantaCitySettings();

	/**
	 * Maps (package names such as /Engine/Maps/Entry) on which the downtown district is
	 * generated at runtime. Authored maps that are not listed here are left untouched.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Generation")
	TArray<FString> GeneratedCityMaps;

	/**
	 * Material used for every generated surface. It must expose the parameters Color (vector),
	 * Roughness, Metallic and Emissive (scalars) and allow instanced static meshes.
	 * Created by Tools/Setup/create_surface_material.py.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Generation")
	TSoftObjectPtr<UMaterialInterface> SurfaceMaterial;

	/** Time of day (hours) when a server starts. Late afternoon, so the first session sees dusk. */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "0.0", ClampMax = "24.0"))
	float StartTimeOfDay;

	/** Real minutes one in-game day lasts. */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "1.0"))
	float DayLengthMinutes;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaSkyRig.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;

/**
 * Outdoor lighting for generated maps: sun, moon, physical sky, real-time sky light, height fog
 * and a light post-process. Spawned locally on clients and listen servers (never on a dedicated
 * server). It follows the world clock (UAtlantaCitySubsystem::GetTimeOfDay): the sun crosses the
 * sky from east to west and the moon takes over after dusk.
 */
UCLASS(NotPlaceable, Transient)
class ATLANTAWORLD_API AAtlantaSkyRig : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaSkyRig();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyTimeOfDay(float Hours);

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UPostProcessComponent> PostProcess;
};

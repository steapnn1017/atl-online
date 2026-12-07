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
 * Outdoor lighting for generated maps: sun, physical sky, real-time sky light, height fog and a
 * light post-process. Spawned locally on clients and listen servers (never on a dedicated server).
 * A later phase replaces the fixed sun with the day/night cycle.
 */
UCLASS(NotPlaceable, Transient)
class ATLANTAWORLD_API AAtlantaSkyRig : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaSkyRig();

	void SetSunRotation(const FRotator& NewRotation);

private:
	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	UPROPERTY(VisibleAnywhere, Category = "Lighting")
	TObjectPtr<UPostProcessComponent> PostProcess;
};

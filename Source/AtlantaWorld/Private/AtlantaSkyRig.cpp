#include "AtlantaSkyRig.h"

#include "AtlantaCitySubsystem.h"
#include "AtlantaWorldClock.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"

AAtlantaSkyRig::AAtlantaSkyRig()
{
	// The sun moves a fraction of a degree per second at the default day length.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	bReplicates = false;
	SetCanBeDamaged(false);

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	// Physical units: a 10 lux sun with the extended auto-exposure range matches the engine's
	// default outdoor setup, so exposure adapts sensibly between street and interiors.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(SceneRoot);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(10.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.93f, 0.84f));
	Sun->SetAtmosphereSunLight(true);

	// Cool, faint moonlight so streets stay readable at night; it never touches the sky atmosphere.
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(SceneRoot);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetIntensity(0.f);
	Moon->SetLightColor(FLinearColor(0.62f, 0.72f, 1.f));
	Moon->SetCastShadows(false);
	Moon->SetVisibility(false);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(SceneRoot);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(SceneRoot);
	HeightFog->SetFogDensity(0.015f);
	HeightFog->SetFogHeightFalloff(0.2f);
	HeightFog->SetStartDistance(4000.f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(SceneRoot);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	PostProcess->Settings.VignetteIntensity = 0.25f;

	// Limit how far auto exposure brightens a dark scene (EV100 with the extended luminance
	// range), otherwise night is exposed up to a dull grey day and lamps lose their glow.
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = 0.f;
}

void AAtlantaSkyRig::BeginPlay()
{
	Super::BeginPlay();

	// Correct sky from the first frame, before the first tick.
	if (const UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this))
	{
		ApplyTimeOfDay(CitySubsystem->GetTimeOfDay());
	}
}

void AAtlantaSkyRig::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (const UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this))
	{
		ApplyTimeOfDay(CitySubsystem->GetTimeOfDay());
	}
}

void AAtlantaSkyRig::ApplyTimeOfDay(float Hours)
{
	const float SunElevation = AtlantaSky::GetSunElevation(Hours);
	const float SunYaw = AtlantaSky::GetSunLightYaw(Hours);

	// A directional light shines along its forward vector: negative pitch points it down.
	Sun->SetWorldRotation(FRotator(-SunElevation, SunYaw, 0.f));
	// Below the horizon the atmosphere already darkens it; hiding it skips its shadow cost.
	Sun->SetVisibility(SunElevation > -4.f);

	// The moon rides roughly opposite the sun, high enough to light the streets all night.
	const float NightAmount = AtlantaSky::GetNightAmount(Hours);
	const float MoonElevation = FMath::Max(-SunElevation, 25.f);
	Moon->SetWorldRotation(FRotator(-MoonElevation, SunYaw + 180.f, 0.f));
	Moon->SetIntensity(0.15f * NightAmount);
	Moon->SetVisibility(NightAmount > 0.01f);
}

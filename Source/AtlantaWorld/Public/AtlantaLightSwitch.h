#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "AtlantaLightSwitch.generated.h"

class APawn;
class UAtlantaInteractableComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** One ceiling light of a room: a glowing panel with a point light under it. */
USTRUCT()
struct ATLANTAWORLD_API FAtlantaRoomLight
{
	GENERATED_BODY()

	/** World position of the panel's underside (cm). */
	UPROPERTY()
	FVector_NetQuantize10 Location = FVector::ZeroVector;

	/** Panel footprint along world X and Y (cm). */
	UPROPERTY()
	FVector2D PanelSize = FVector2D(120.0, 60.0);

	UPROPERTY()
	float Lumens = 3000.f;

	UPROPERTY()
	float AttenuationRadius = 800.f;
};

/**
 * A wall switch that turns a room's ceiling lights on and off for everyone.
 *
 * The server spawns it with the room's light list (sent once, on spawn) and owns the on/off
 * state, which replicates. Every machine that renders builds the lights itself from the list,
 * so nothing but one bool changes over the network when someone flips the switch.
 *
 * The actor origin is the switch on the wall; local +X points out of the wall into the room.
 */
UCLASS(NotPlaceable)
class ATLANTAWORLD_API AAtlantaLightSwitch : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaLightSwitch();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Call between SpawnActorDeferred and FinishSpawning. */
	void SetRoomLights(const TArray<FAtlantaRoomLight>& InRoomLights) { RoomLights = InRoomLights; }

	bool AreLightsOn() const { return bLightsOn; }

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* InteractedComponent, APawn* InstigatorPawn);

	UFUNCTION()
	void OnRep_LightsOn();

	void CreateRoomLights();
	void ApplyLightState();

	UPROPERTY(VisibleAnywhere, Category = "Switch")
	TObjectPtr<UStaticMeshComponent> Plate;

	UPROPERTY(VisibleAnywhere, Category = "Switch")
	TObjectPtr<UStaticMeshComponent> Rocker;

	UPROPERTY(VisibleAnywhere, Category = "Switch")
	TObjectPtr<UAtlantaInteractableComponent> InteractPoint;

	UPROPERTY(Replicated)
	TArray<FAtlantaRoomLight> RoomLights;

	UPROPERTY(ReplicatedUsing = OnRep_LightsOn)
	bool bLightsOn = true;

	/** Built locally from RoomLights where the game renders (not on dedicated servers). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PanelMaterial;
};

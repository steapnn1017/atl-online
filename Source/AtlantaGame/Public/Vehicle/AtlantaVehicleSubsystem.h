#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AtlantaVehicleSubsystem.generated.h"

class AAtlantaDrivableVehicle;
class APawn;
class APlayerState;

/**
 * Server side of drivable cars in the generated city.
 *
 * At the start it parks two loaner cars (anyone may drive them) in the driving aisle of the
 * surface parking lot where the car kiosk stands. When a player buys a car at the kiosk, or an
 * owner comes back to collect theirs, it parks that player's own car in the next free bay of the
 * same aisle. Each player has at most one delivered car at a time: collecting again replaces the
 * previous one unless somebody is sitting in it.
 *
 * Owned vehicle ids are saved with the player profile; where a car was parked is not saved.
 */
UCLASS()
class ATLANTAGAME_API UAtlantaVehicleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleVehicleDelivery(APawn* Buyer, FName InVehicleId, const FText& InDisplayName);
	AAtlantaDrivableVehicle* SpawnVehicle(const FTransform& SpawnTransform, FName InVehicleId, const FText& InDisplayName, uint8 InStyle,
		APlayerState* InOwnerState);
	bool FindFreeParkingBay(FTransform& OutTransform) const;
	void ForgetDestroyedVehicles();

	/** Bays in the parking aisle, nearest to the kiosk first. */
	TArray<FTransform> ParkingBays;

	TArray<TWeakObjectPtr<AAtlantaDrivableVehicle>> Vehicles;

	FDelegateHandle DeliveryHandle;
};

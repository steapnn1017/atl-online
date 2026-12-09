#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaLifestyleVendor.generated.h"

class UAtlantaInteractableComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class APawn;

/**
 * Server only: a player bought a vehicle here, or came back to collect one they already own.
 * The game module listens and parks the car nearby; this module cannot depend on it.
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FAtlantaVehicleDeliveryRequested, APawn* /*Buyer*/, FName /*VehicleId*/, const FText& /*DisplayName*/);

/** Server-priced purchase point for one fictional lifestyle catalog entry. */
UCLASS(NotPlaceable)
class ATLANTAECONOMY_API AAtlantaLifestyleVendor : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaLifestyleVendor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void ConfigureOffer(EAtlantaLifestyleCategory Category, FName ItemId, const FText& DisplayName, int64 Price);

	/** Fired on the server after a vehicle purchase, or when an owner collects their vehicle again. */
	static FAtlantaVehicleDeliveryRequested OnVehicleDeliveryRequested;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* Interactable, APawn* InstigatorPawn);

	UFUNCTION()
	void OnRep_Offer();

	void RefreshOffer();

	UPROPERTY(VisibleAnywhere, Category = "Vendor")
	TObjectPtr<UAtlantaInteractableComponent> Interactable;

	UPROPERTY(VisibleAnywhere, Category = "Vendor")
	TObjectPtr<UStaticMeshComponent> DisplayMesh;

	UPROPERTY(VisibleAnywhere, Category = "Vendor")
	TObjectPtr<UTextRenderComponent> DisplayText;

	UPROPERTY(ReplicatedUsing = OnRep_Offer)
	EAtlantaLifestyleCategory OfferCategory = EAtlantaLifestyleCategory::Vehicle;

	UPROPERTY(ReplicatedUsing = OnRep_Offer)
	FName OfferItemId = NAME_None;

	UPROPERTY(ReplicatedUsing = OnRep_Offer)
	FText OfferDisplayName;

	UPROPERTY(ReplicatedUsing = OnRep_Offer)
	int64 OfferPrice = 0;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaLifestyleVendor.generated.h"

class UAtlantaInteractableComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class APawn;

/** Server-priced purchase point for one fictional lifestyle catalog entry. */
UCLASS(NotPlaceable)
class ATLANTAECONOMY_API AAtlantaLifestyleVendor : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaLifestyleVendor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void ConfigureOffer(EAtlantaLifestyleCategory Category, FName ItemId, const FText& DisplayName, int64 Price);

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

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaCriminalContractPoint.generated.h"

class APawn;
class UAtlantaInteractableComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Server-configured pickup or drop-off point for a repeatable criminal contract. */
UCLASS(NotPlaceable)
class ATLANTAECONOMY_API AAtlantaCriminalContractPoint : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaCriminalContractPoint();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void ConfigureContract(FName ContractId, FName ContrabandItemId, const FText& DisplayName,
		int32 RequiredReputation, int64 CashReward, int32 ReputationReward, uint8 WantedLevel, bool bDropOffPoint);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* Interactable, APawn* InstigatorPawn);

	UFUNCTION()
	void OnRep_ContractConfiguration();

	void RefreshPresentation();

	UPROPERTY(VisibleAnywhere, Category = "Contract")
	TObjectPtr<UAtlantaInteractableComponent> Interactable;

	UPROPERTY(VisibleAnywhere, Category = "Contract")
	TObjectPtr<UStaticMeshComponent> DisplayMesh;

	UPROPERTY(VisibleAnywhere, Category = "Contract")
	TObjectPtr<UTextRenderComponent> DisplayText;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	FName ContractId = NAME_None;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	FName ContrabandItemId = NAME_None;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	FText DisplayName;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	int32 RequiredReputation = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	int64 CashReward = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	int32 ReputationReward = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	uint8 WantedLevel = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ContractConfiguration)
	bool bDropOffPoint = false;
};

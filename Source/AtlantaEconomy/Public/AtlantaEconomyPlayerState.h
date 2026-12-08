#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AtlantaEconomyPlayerState.generated.h"

class UAtlantaInventoryComponent;

UENUM(BlueprintType)
enum class EAtlantaLifestyleCategory : uint8
{
	Vehicle,
	Property,
	Clothing
};

/**
 * Server-owned player economy state. Cash, bank balance, reputation and inventory are owner-only;
 * wanted level replicates to the session so law-enforcement systems can react later.
 */
UCLASS()
class ATLANTAECONOMY_API AAtlantaEconomyPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AAtlantaEconomyPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool AddCash(int64 Amount);
	bool DepositCash(int64 Amount);
	bool WithdrawCash(int64 Amount);
	void AddCriminalReputation(int32 Amount);
	void RaiseWantedLevel(uint8 MinimumLevel);
	bool PurchaseLifestyleItem(EAtlantaLifestyleCategory Category, FName ItemId, int64 Price);

	int64 GetCash() const { return Cash; }
	int64 GetBankBalance() const { return BankBalance; }
	int32 GetCriminalReputation() const { return CriminalReputation; }
	uint8 GetWantedLevel() const { return WantedLevel; }
	UAtlantaInventoryComponent* GetInventory() const { return Inventory; }
	const TArray<FName>& GetOwnedVehicleIds() const { return OwnedVehicleIds; }
	const TArray<FName>& GetOwnedPropertyIds() const { return OwnedPropertyIds; }
	const TArray<FName>& GetOwnedClothingIds() const { return OwnedClothingIds; }

protected:
	virtual void BeginPlay() override;

private:
	void ScheduleWantedDecay();
	void DecayWantedLevel();

	UPROPERTY(VisibleAnywhere, Category = "Economy")
	TObjectPtr<UAtlantaInventoryComponent> Inventory;

	UPROPERTY(Replicated)
	int64 Cash = 500;

	UPROPERTY(Replicated)
	int64 BankBalance = 0;

	UPROPERTY(Replicated)
	int32 CriminalReputation = 0;

	UPROPERTY(Replicated)
	uint8 WantedLevel = 0;

	UPROPERTY(Replicated)
	TArray<FName> OwnedVehicleIds;

	UPROPERTY(Replicated)
	TArray<FName> OwnedPropertyIds;

	UPROPERTY(Replicated)
	TArray<FName> OwnedClothingIds;

	FTimerHandle WantedDecayTimer;
};

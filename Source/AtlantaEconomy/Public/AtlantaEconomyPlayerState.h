#pragma once

#include "CoreMinimal.h"
#include "AtlantaInventoryComponent.h"
#include "GameFramework/PlayerState.h"
#include "AtlantaEconomyPlayerState.generated.h"

class UAtlantaInventoryComponent;

USTRUCT()
struct ATLANTAECONOMY_API FAtlantaPlayerProfileSnapshot
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SchemaVersion = 1;

	UPROPERTY()
	int64 Cash = 500;

	UPROPERTY()
	int64 BankBalance = 0;

	UPROPERTY()
	int32 CriminalReputation = 0;

	UPROPERTY()
	uint8 WantedLevel = 0;

	UPROPERTY()
	TArray<FAtlantaInventoryEntry> Inventory;

	UPROPERTY()
	TArray<FName> VehicleIds;

	UPROPERTY()
	TArray<FName> PropertyIds;

	UPROPERTY()
	TArray<FName> ClothingIds;

	UPROPERTY()
	FName ActiveCriminalContractId = NAME_None;

	UPROPERTY()
	FName ActiveCriminalContrabandItemId = NAME_None;

	UPROPERTY()
	int64 LastCriminalContractCompletionUtc = 0;
};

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
	bool AcceptCriminalContract(FName ContractId, FName ContrabandItemId, int32 RequiredReputation);
	bool CompleteCriminalContract(FName ContractId, FName ContrabandItemId, int64 CashReward, int32 ReputationReward, uint8 WantedLevel);
	FName GetActiveCriminalContractId() const { return ActiveCriminalContractId; }
	int32 GetCriminalContractCooldownRemainingSeconds() const;

	int64 GetCash() const { return Cash; }
	int64 GetBankBalance() const { return BankBalance; }
	int32 GetCriminalReputation() const { return CriminalReputation; }
	uint8 GetWantedLevel() const { return WantedLevel; }
	UAtlantaInventoryComponent* GetInventory() const { return Inventory; }
	const TArray<FName>& GetOwnedVehicleIds() const { return OwnedVehicleIds; }
	const TArray<FName>& GetOwnedPropertyIds() const { return OwnedPropertyIds; }
	const TArray<FName>& GetOwnedClothingIds() const { return OwnedClothingIds; }
	bool CreatePersistenceSnapshot(FAtlantaPlayerProfileSnapshot& OutSnapshot) const;
	bool ApplyPersistenceSnapshot(const FAtlantaPlayerProfileSnapshot& Snapshot, int64 Revision, const FString& AccountId);
	void MarkNewPersistentAccount(const FString& AccountId);
	bool BeginPersistentLoad(const FString& AccountId);
	void FailPersistentLoad();
	bool IsPersistentProfileLoaded() const { return bPersistentProfileLoaded; }
	bool IsEconomyReady() const { return bEconomyReady; }
	bool BeginPersistentSave();
	void CompletePersistentSave(int64 NewRevision);
	void FailPersistentSave();
	const FString& GetPersistenceAccountId() const { return PersistenceAccountId; }
	int64 GetPersistenceRevision() const { return PersistenceRevision; }

protected:
	virtual void BeginPlay() override;

private:
	void ScheduleWantedDecay();
	void DecayWantedLevel();
	bool bPersistentProfileLoaded = false;
	bool bPersistentSaveInFlight = false;
	bool bPersistentLoadInFlight = false;
	bool bEconomyReady = true;
	FString PersistenceAccountId;
	int64 PersistenceRevision = 0;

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

	UPROPERTY(Replicated)
	FName ActiveCriminalContractId = NAME_None;

	UPROPERTY(Replicated)
	FName ActiveCriminalContrabandItemId = NAME_None;

	UPROPERTY(Replicated)
	int64 LastCriminalContractCompletionUtc = 0;

	FTimerHandle WantedDecayTimer;
};

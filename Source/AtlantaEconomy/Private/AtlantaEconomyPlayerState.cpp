#include "AtlantaEconomyPlayerState.h"

#include "AtlantaEconomyLog.h"
#include "AtlantaInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "Misc/DateTime.h"
#include "TimerManager.h"

namespace
{
	constexpr int64 MaxAccountBalance = 2'000'000'000;
	constexpr uint8 MaxWantedLevel = 5;
	constexpr float WantedDecayIntervalSeconds = 45.f;
	constexpr int64 CriminalContractCooldownSeconds = 300;
	constexpr int64 MaximumProfileTimestampUtc = 4'102'444'800;
}

AAtlantaEconomyPlayerState::AAtlantaEconomyPlayerState()
{
	bReplicates = true;
	Inventory = CreateDefaultSubobject<UAtlantaInventoryComponent>(TEXT("Inventory"));
}

void AAtlantaEconomyPlayerState::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && Cash == 0 && BankBalance == 0)
	{
		Cash = 500;
	}
}

void AAtlantaEconomyPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, Cash, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, BankBalance, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, CriminalReputation, COND_OwnerOnly);
	DOREPLIFETIME(AAtlantaEconomyPlayerState, WantedLevel);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, OwnedVehicleIds, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, OwnedPropertyIds, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, OwnedClothingIds, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, ActiveCriminalContractId, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, ActiveCriminalContrabandItemId, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AAtlantaEconomyPlayerState, LastCriminalContractCompletionUtc, COND_OwnerOnly);
}

bool AAtlantaEconomyPlayerState::AddCash(int64 Amount)
{
	if (!HasAuthority() || !bEconomyReady || Amount <= 0 || Amount > MaxAccountBalance || Cash > MaxAccountBalance - Amount)
	{
		return false;
	}
	Cash += Amount;
	ForceNetUpdate();
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Cash transaction: player=%s delta=+%lld cash=%lld"), *GetPlayerName(), Amount, Cash);
	return true;
}

bool AAtlantaEconomyPlayerState::DepositCash(int64 Amount)
{
	if (!HasAuthority() || !bEconomyReady || Amount <= 0 || Amount > Cash || BankBalance > MaxAccountBalance - Amount)
	{
		return false;
	}
	Cash -= Amount;
	BankBalance += Amount;
	ForceNetUpdate();
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Bank deposit: player=%s amount=%lld cash=%lld bank=%lld"), *GetPlayerName(), Amount, Cash, BankBalance);
	return true;
}

bool AAtlantaEconomyPlayerState::WithdrawCash(int64 Amount)
{
	if (!HasAuthority() || !bEconomyReady || Amount <= 0 || Amount > BankBalance || Cash > MaxAccountBalance - Amount)
	{
		return false;
	}
	BankBalance -= Amount;
	Cash += Amount;
	ForceNetUpdate();
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Bank withdrawal: player=%s amount=%lld cash=%lld bank=%lld"), *GetPlayerName(), Amount, Cash, BankBalance);
	return true;
}

void AAtlantaEconomyPlayerState::AddCriminalReputation(int32 Amount)
{
	if (!HasAuthority() || !bEconomyReady || Amount <= 0 || CriminalReputation > MAX_int32 - Amount)
	{
		return;
	}
	CriminalReputation += Amount;
	ForceNetUpdate();
}

void AAtlantaEconomyPlayerState::RaiseWantedLevel(uint8 MinimumLevel)
{
	if (!HasAuthority() || !bEconomyReady)
	{
		return;
	}
	WantedLevel = FMath::Max(WantedLevel, FMath::Min(MinimumLevel, MaxWantedLevel));
	ForceNetUpdate();
	ScheduleWantedDecay();
}

bool AAtlantaEconomyPlayerState::CreatePersistenceSnapshot(FAtlantaPlayerProfileSnapshot& OutSnapshot) const
{
	if (!HasAuthority() || !Inventory || !bPersistentProfileLoaded)
	{
		return false;
	}
	OutSnapshot.SchemaVersion = 1;
	OutSnapshot.Cash = Cash;
	OutSnapshot.BankBalance = BankBalance;
	OutSnapshot.CriminalReputation = CriminalReputation;
	OutSnapshot.WantedLevel = WantedLevel;
	OutSnapshot.Inventory = Inventory->GetItems();
	OutSnapshot.VehicleIds = OwnedVehicleIds;
	OutSnapshot.PropertyIds = OwnedPropertyIds;
	OutSnapshot.ClothingIds = OwnedClothingIds;
	OutSnapshot.ActiveCriminalContractId = ActiveCriminalContractId;
	OutSnapshot.ActiveCriminalContrabandItemId = ActiveCriminalContrabandItemId;
	OutSnapshot.LastCriminalContractCompletionUtc = LastCriminalContractCompletionUtc;
	return true;
}

bool AAtlantaEconomyPlayerState::ApplyPersistenceSnapshot(const FAtlantaPlayerProfileSnapshot& Snapshot, int64 Revision, const FString& AccountId)
{
	if (!HasAuthority() || AccountId.IsEmpty() || AccountId.Len() > 128 || !Inventory || Snapshot.SchemaVersion != 1 || Revision < 1 ||
		Snapshot.Cash < 0 || Snapshot.Cash > MaxAccountBalance || Snapshot.BankBalance < 0 ||
		Snapshot.BankBalance > MaxAccountBalance || Snapshot.CriminalReputation < 0 || Snapshot.WantedLevel > MaxWantedLevel ||
		Snapshot.LastCriminalContractCompletionUtc < 0 || Snapshot.LastCriminalContractCompletionUtc > MaximumProfileTimestampUtc ||
		Snapshot.VehicleIds.Num() > 256 || Snapshot.PropertyIds.Num() > 256 || Snapshot.ClothingIds.Num() > 256)
	{
		return false;
	}

	const auto AreUniqueNonEmptyIds = [](const TArray<FName>& ItemIds)
	{
		TSet<FName> UniqueIds;
		for (const FName ItemId : ItemIds)
		{
			if (ItemId.IsNone() || UniqueIds.Contains(ItemId))
			{
				return false;
			}
			UniqueIds.Add(ItemId);
		}
		return true;
	};
	const bool bHasRequiredContraband = Snapshot.Inventory.ContainsByPredicate([&Snapshot](const FAtlantaInventoryEntry& Entry)
	{
		return Entry.ItemId == Snapshot.ActiveCriminalContrabandItemId && Entry.Quantity >= 1;
	});
	const bool bHasConsistentActiveContract = Snapshot.ActiveCriminalContractId.IsNone()
		? Snapshot.ActiveCriminalContrabandItemId.IsNone()
		: !Snapshot.ActiveCriminalContrabandItemId.IsNone() && bHasRequiredContraband;
	if (!AreUniqueNonEmptyIds(Snapshot.VehicleIds) || !AreUniqueNonEmptyIds(Snapshot.PropertyIds) ||
		!AreUniqueNonEmptyIds(Snapshot.ClothingIds) ||
		!bHasConsistentActiveContract ||
		!Inventory->ReplaceItemsFromServerSnapshot(Snapshot.Inventory))
	{
		return false;
	}

	Cash = Snapshot.Cash;
	BankBalance = Snapshot.BankBalance;
	CriminalReputation = Snapshot.CriminalReputation;
	WantedLevel = Snapshot.WantedLevel;
	OwnedVehicleIds = Snapshot.VehicleIds;
	OwnedPropertyIds = Snapshot.PropertyIds;
	OwnedClothingIds = Snapshot.ClothingIds;
	ActiveCriminalContractId = Snapshot.ActiveCriminalContractId;
	ActiveCriminalContrabandItemId = Snapshot.ActiveCriminalContrabandItemId;
	LastCriminalContractCompletionUtc = Snapshot.LastCriminalContractCompletionUtc;
	PersistenceRevision = Revision;
	PersistenceAccountId = AccountId;
	bPersistentProfileLoaded = true;
	bPersistentLoadInFlight = false;
	bEconomyReady = true;
	if (WantedLevel > 0)
	{
		ScheduleWantedDecay();
	}
	ForceNetUpdate();
	return true;
}

bool AAtlantaEconomyPlayerState::AcceptCriminalContract(FName ContractId, FName ContrabandItemId, int32 RequiredReputation)
{
	if (!HasAuthority() || !bEconomyReady || ContractId.IsNone() || ContrabandItemId.IsNone() ||
		RequiredReputation < 0 || CriminalReputation < RequiredReputation || !ActiveCriminalContractId.IsNone() ||
		GetCriminalContractCooldownRemainingSeconds() > 0 || !Inventory || !Inventory->AddItem(ContrabandItemId, 1))
	{
		return false;
	}
	ActiveCriminalContractId = ContractId;
	ActiveCriminalContrabandItemId = ContrabandItemId;
	ForceNetUpdate();
	return true;
}

bool AAtlantaEconomyPlayerState::CompleteCriminalContract(FName ContractId, FName ContrabandItemId,
	int64 CashReward, int32 ReputationReward, uint8 NewWantedLevel)
{
	if (!HasAuthority() || !bEconomyReady || ContractId.IsNone() || ActiveCriminalContractId != ContractId ||
		ActiveCriminalContrabandItemId != ContrabandItemId ||
		ContrabandItemId.IsNone() || CashReward <= 0 || CashReward > MaxAccountBalance ||
		Cash > MaxAccountBalance - CashReward || ReputationReward <= 0 ||
		CriminalReputation > MAX_int32 - ReputationReward || NewWantedLevel > MaxWantedLevel || !Inventory ||
		Inventory->GetItemCount(ContrabandItemId) < 1)
	{
		return false;
	}

	if (!Inventory->RemoveItem(ContrabandItemId, 1))
	{
		return false;
	}
	Cash += CashReward;
	CriminalReputation += ReputationReward;
	WantedLevel = FMath::Max(WantedLevel, NewWantedLevel);
	ActiveCriminalContractId = NAME_None;
	ActiveCriminalContrabandItemId = NAME_None;
	LastCriminalContractCompletionUtc = FDateTime::UtcNow().ToUnixTimestamp();
	if (WantedLevel > 0)
	{
		ScheduleWantedDecay();
	}
	ForceNetUpdate();
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Criminal contract paid: player=%s contract=%s cash=%lld rep=%d wanted=%d"),
		*GetPlayerName(), *ContractId.ToString(), CashReward, ReputationReward, WantedLevel);
	return true;
}

int32 AAtlantaEconomyPlayerState::GetCriminalContractCooldownRemainingSeconds() const
{
	if (LastCriminalContractCompletionUtc <= 0)
	{
		return 0;
	}
	const int64 CurrentTimeUtc = FDateTime::UtcNow().ToUnixTimestamp();
	const int64 CooldownEndUtc = LastCriminalContractCompletionUtc + CriminalContractCooldownSeconds;
	return static_cast<int32>(FMath::Clamp<int64>(CooldownEndUtc - CurrentTimeUtc, 0, CriminalContractCooldownSeconds));
}

void AAtlantaEconomyPlayerState::MarkNewPersistentAccount(const FString& AccountId)
{
	if (!HasAuthority() || AccountId.IsEmpty() || AccountId.Len() > 128)
	{
		return;
	}
	PersistenceAccountId = AccountId;
	PersistenceRevision = 0;
	LastCriminalContractCompletionUtc = 0;
	ActiveCriminalContractId = NAME_None;
	ActiveCriminalContrabandItemId = NAME_None;
	bPersistentProfileLoaded = true;
	bPersistentLoadInFlight = false;
	bEconomyReady = true;
}

bool AAtlantaEconomyPlayerState::BeginPersistentLoad(const FString& AccountId)
{
	if (!HasAuthority() || AccountId.IsEmpty() || AccountId.Len() > 128 || bPersistentLoadInFlight || bPersistentProfileLoaded)
	{
		return false;
	}
	PersistenceAccountId = AccountId;
	bPersistentLoadInFlight = true;
	bEconomyReady = false;
	return true;
}

void AAtlantaEconomyPlayerState::FailPersistentLoad()
{
	if (HasAuthority())
	{
		bPersistentLoadInFlight = false;
		bEconomyReady = false;
	}
}

bool AAtlantaEconomyPlayerState::BeginPersistentSave()
{
	if (!HasAuthority() || !bPersistentProfileLoaded || bPersistentSaveInFlight || PersistenceAccountId.IsEmpty())
	{
		return false;
	}
	bPersistentSaveInFlight = true;
	return true;
}

void AAtlantaEconomyPlayerState::CompletePersistentSave(int64 NewRevision)
{
	if (HasAuthority())
	{
		if (NewRevision > PersistenceRevision)
		{
			PersistenceRevision = NewRevision;
		}
		bPersistentSaveInFlight = false;
		bEconomyReady = true;
	}
}

void AAtlantaEconomyPlayerState::FailPersistentSave()
{
	if (HasAuthority())
	{
		bPersistentSaveInFlight = false;
		if (bPersistentProfileLoaded)
		{
			bEconomyReady = false;
		}
	}
}

bool AAtlantaEconomyPlayerState::PurchaseLifestyleItem(EAtlantaLifestyleCategory Category, FName ItemId, int64 Price)
{
	if (!HasAuthority() || !bEconomyReady || ItemId.IsNone() || Price <= 0 || Price > MaxAccountBalance || Price > Cash)
	{
		return false;
	}

	TArray<FName>* OwnershipList = nullptr;
	switch (Category)
	{
	case EAtlantaLifestyleCategory::Vehicle:
		OwnershipList = &OwnedVehicleIds;
		break;
	case EAtlantaLifestyleCategory::Property:
		OwnershipList = &OwnedPropertyIds;
		break;
	case EAtlantaLifestyleCategory::Clothing:
		OwnershipList = &OwnedClothingIds;
		break;
	default:
		return false;
	}

	if (!OwnershipList || OwnershipList->Contains(ItemId))
	{
		return false;
	}

	Cash -= Price;
	OwnershipList->Add(ItemId);
	ForceNetUpdate();
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Lifestyle purchase: player=%s category=%d item=%s price=%lld balance=%lld"),
		*GetPlayerName(), static_cast<int32>(Category), *ItemId.ToString(), Price, Cash);
	return true;
}

void AAtlantaEconomyPlayerState::ScheduleWantedDecay()
{
	GetWorldTimerManager().ClearTimer(WantedDecayTimer);
	GetWorldTimerManager().SetTimer(WantedDecayTimer, this, &AAtlantaEconomyPlayerState::DecayWantedLevel,
		WantedDecayIntervalSeconds, true);
}

void AAtlantaEconomyPlayerState::DecayWantedLevel()
{
	if (!HasAuthority() || WantedLevel == 0)
	{
		GetWorldTimerManager().ClearTimer(WantedDecayTimer);
		return;
	}
	--WantedLevel;
	ForceNetUpdate();
	if (WantedLevel == 0)
	{
		GetWorldTimerManager().ClearTimer(WantedDecayTimer);
	}
}

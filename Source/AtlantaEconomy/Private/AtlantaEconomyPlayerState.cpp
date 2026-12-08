#include "AtlantaEconomyPlayerState.h"

#include "AtlantaEconomyLog.h"
#include "AtlantaInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	constexpr int64 MaxAccountBalance = 2'000'000'000;
	constexpr uint8 MaxWantedLevel = 5;
	constexpr float WantedDecayIntervalSeconds = 45.f;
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
	return true;
}

bool AAtlantaEconomyPlayerState::ApplyPersistenceSnapshot(const FAtlantaPlayerProfileSnapshot& Snapshot, int64 Revision, const FString& AccountId)
{
	if (!HasAuthority() || AccountId.IsEmpty() || AccountId.Len() > 128 || !Inventory || Snapshot.SchemaVersion != 1 || Revision < 1 ||
		Snapshot.Cash < 0 || Snapshot.Cash > MaxAccountBalance || Snapshot.BankBalance < 0 ||
		Snapshot.BankBalance > MaxAccountBalance || Snapshot.CriminalReputation < 0 || Snapshot.WantedLevel > MaxWantedLevel ||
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
	if (!AreUniqueNonEmptyIds(Snapshot.VehicleIds) || !AreUniqueNonEmptyIds(Snapshot.PropertyIds) ||
		!AreUniqueNonEmptyIds(Snapshot.ClothingIds) || !Inventory->ReplaceItemsFromServerSnapshot(Snapshot.Inventory))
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

void AAtlantaEconomyPlayerState::MarkNewPersistentAccount(const FString& AccountId)
{
	if (!HasAuthority() || AccountId.IsEmpty() || AccountId.Len() > 128)
	{
		return;
	}
	PersistenceAccountId = AccountId;
	PersistenceRevision = 0;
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

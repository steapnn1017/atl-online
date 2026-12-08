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
}

bool AAtlantaEconomyPlayerState::AddCash(int64 Amount)
{
	if (!HasAuthority() || Amount <= 0 || Amount > MaxAccountBalance || Cash > MaxAccountBalance - Amount)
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
	if (!HasAuthority() || Amount <= 0 || Amount > Cash || BankBalance > MaxAccountBalance - Amount)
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
	if (!HasAuthority() || Amount <= 0 || Amount > BankBalance || Cash > MaxAccountBalance - Amount)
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
	if (!HasAuthority() || Amount <= 0 || CriminalReputation > MAX_int32 - Amount)
	{
		return;
	}
	CriminalReputation += Amount;
	ForceNetUpdate();
}

void AAtlantaEconomyPlayerState::RaiseWantedLevel(uint8 MinimumLevel)
{
	if (!HasAuthority())
	{
		return;
	}
	WantedLevel = FMath::Max(WantedLevel, FMath::Min(MinimumLevel, MaxWantedLevel));
	ForceNetUpdate();
	ScheduleWantedDecay();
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

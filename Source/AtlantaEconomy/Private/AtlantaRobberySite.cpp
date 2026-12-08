#include "AtlantaRobberySite.h"

#include "AtlantaEconomyLog.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaInteractableComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "AtlantaRobberySite"

AAtlantaRobberySite::AAtlantaRobberySite()
{
	bReplicates = true;
	SetReplicateMovement(false);
	SetNetCullDistanceSquared(FMath::Square(40000.f));
	SetCanBeDamaged(false);

	Interactable = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("RobberyInteractable"));
	RootComponent = Interactable;
	Interactable->SetPromptText(LOCTEXT("RobCashier", "Rob cashier"));
}

void AAtlantaRobberySite::BeginPlay()
{
	Super::BeginPlay();
	RefreshPrompt();
	if (HasAuthority())
	{
		Interactable->OnInteracted.AddDynamic(this, &AAtlantaRobberySite::HandleInteracted);
	}
}

void AAtlantaRobberySite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAtlantaRobberySite, State);
	DOREPLIFETIME(AAtlantaRobberySite, StateEndServerTime);
}

float AAtlantaRobberySite::GetProgressFraction() const
{
	if (State != EAtlantaRobberyState::InProgress || ProgressSeconds <= 0.f)
	{
		return 0.f;
	}
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Clamp(1.f - static_cast<float>((StateEndServerTime - ServerNow) / ProgressSeconds), 0.f, 1.f);
}

void AAtlantaRobberySite::HandleInteracted(UAtlantaInteractableComponent* InteractedComponent, APawn* InstigatorPawn)
{
	if (!HasAuthority() || State != EAtlantaRobberyState::Ready || !IsValid(InstigatorPawn))
	{
		return;
	}

	AAtlantaEconomyPlayerState* EconomyState = Cast<AAtlantaEconomyPlayerState>(InstigatorPawn->GetPlayerState());
	if (!EconomyState || !EconomyState->IsEconomyReady() || !EconomyState->GetInventory())
	{
		return;
	}

	ActiveRobber = InstigatorPawn;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	SetState(EAtlantaRobberyState::InProgress, ServerNow + ProgressSeconds);
	Interactable->SetInteractionEnabled(false);
	GetWorldTimerManager().SetTimer(ProgressTimer, this, &AAtlantaRobberySite::CompleteRobbery, ProgressSeconds, false);
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Robbery started: site=%s player=%s"), *GetName(), *EconomyState->GetPlayerName());
}

void AAtlantaRobberySite::CompleteRobbery()
{
	if (!HasAuthority() || State != EAtlantaRobberyState::InProgress)
	{
		return;
	}

	APawn* RobberPawn = ActiveRobber.Get();
	AAtlantaEconomyPlayerState* EconomyState = IsValid(RobberPawn) ? Cast<AAtlantaEconomyPlayerState>(RobberPawn->GetPlayerState()) : nullptr;
	// Recheck at payout. The client never reports the reward or completion result.
	if (!EconomyState || RobberPawn->GetDistanceTo(this) > 500.f)
	{
		CancelRobbery();
		return;
	}

	const int32 LowReward = FMath::Min(MinimumCashReward, MaximumCashReward);
	const int32 HighReward = FMath::Max(MinimumCashReward, MaximumCashReward);
	const int64 Reward = FMath::RandRange(LowReward, HighReward);
	if (!EconomyState->AddCash(Reward))
	{
		UE_LOG(LogAtlantaEconomy, Warning, TEXT("Robbery payout rejected: site=%s player=%s"), *GetName(), *EconomyState->GetPlayerName());
		CancelRobbery();
		return;
	}

	EconomyState->RaiseWantedLevel(WantedLevelOnSuccess);
	EconomyState->AddCriminalReputation(1);
	ActiveRobber.Reset();
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	SetState(EAtlantaRobberyState::Cooldown, ServerNow + CooldownSeconds);
	GetWorldTimerManager().SetTimer(CooldownTimer, this, &AAtlantaRobberySite::FinishCooldown, CooldownSeconds, false);
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Robbery paid: site=%s player=%s reward=%lld wanted=%d"),
		*GetName(), *EconomyState->GetPlayerName(), Reward, EconomyState->GetWantedLevel());
}

void AAtlantaRobberySite::CancelRobbery()
{
	GetWorldTimerManager().ClearTimer(ProgressTimer);
	ActiveRobber.Reset();
	SetState(EAtlantaRobberyState::Ready, 0.0);
	Interactable->SetInteractionEnabled(true);
}

void AAtlantaRobberySite::FinishCooldown()
{
	if (!HasAuthority() || State != EAtlantaRobberyState::Cooldown)
	{
		return;
	}
	SetState(EAtlantaRobberyState::Ready, 0.0);
	Interactable->SetInteractionEnabled(true);
}

void AAtlantaRobberySite::SetState(EAtlantaRobberyState NewState, double EndServerTime)
{
	State = NewState;
	StateEndServerTime = EndServerTime;
	RefreshPrompt();
	ForceNetUpdate();
}

void AAtlantaRobberySite::OnRep_State()
{
	RefreshPrompt();
}

void AAtlantaRobberySite::RefreshPrompt()
{
	if (!Interactable)
	{
		return;
	}
	switch (State)
	{
	case EAtlantaRobberyState::Ready:
		Interactable->SetPromptText(LOCTEXT("RobCashier", "Rob cashier"));
		break;
	case EAtlantaRobberyState::InProgress:
		Interactable->SetPromptText(LOCTEXT("RobberyBusy", "Robbery in progress"));
		break;
	case EAtlantaRobberyState::Cooldown:
		Interactable->SetPromptText(LOCTEXT("RobberyCooldown", "Cashier is unavailable"));
		break;
	default:
		checkNoEntry();
	}
}

#undef LOCTEXT_NAMESPACE

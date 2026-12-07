#include "AtlantaInteractorComponent.h"

#include "AtlantaInteractableComponent.h"
#include "AtlantaInteractionLog.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

UAtlantaInteractorComponent::UAtlantaInteractorComponent()
{
	// Focus only needs to feel instant to a human; 20 Hz is plenty and keeps the cost low.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = 0.05f;

	// Replicated so ServerInteract can be sent and bInteractionBlocked reaches the owner.
	SetIsReplicatedByDefault(true);
}

void UAtlantaInteractorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UAtlantaInteractorComponent, bInteractionBlocked, COND_OwnerOnly);
}

void UAtlantaInteractorComponent::BeginPlay()
{
	Super::BeginPlay();

	// A dedicated server has no local player, so focus is never needed there.
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
	}
}

void UAtlantaInteractorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const bool bCanFocus = OwnerPawn && OwnerPawn->IsLocallyControlled() && !bInteractionBlocked;

	if (bCanFocus)
	{
		FocusedInteractable = FindBestInteractable();
	}
	else
	{
		FocusedInteractable.Reset();
	}
}

void UAtlantaInteractorComponent::TryInteract()
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled() || bInteractionBlocked)
	{
		return;
	}

	if (UAtlantaInteractableComponent* FocusTarget = FocusedInteractable.Get())
	{
		ServerInteract(FocusTarget);
	}
}

void UAtlantaInteractorComponent::SetInteractionBlocked(bool bBlocked)
{
	bInteractionBlocked = bBlocked;
	if (bBlocked)
	{
		FocusedInteractable.Reset();
	}
}

void UAtlantaInteractorComponent::ServerInteract_Implementation(UAtlantaInteractableComponent* Interactable)
{
	// Invalid requests are dropped quietly: a laggy client can legitimately send a stale one,
	// and a cheating client gets nothing back to probe with.
	if (!ValidateRequest(Interactable))
	{
		return;
	}

	LastAcceptedRequestTime = GetWorld()->GetTimeSeconds();
	Interactable->ExecuteInteraction(Cast<APawn>(GetOwner()));
}

UAtlantaInteractableComponent* UAtlantaInteractorComponent::FindBestInteractable() const
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const UWorld* MyWorld = GetWorld();
	if (!OwnerPawn || !MyWorld)
	{
		return nullptr;
	}

	const FVector PawnLocation = OwnerPawn->GetActorLocation();
	const FVector ViewLocation = OwnerPawn->GetPawnViewLocation();

	// Compare directions on the ground plane so looking up or down with the
	// third-person camera does not lose the focus of something right in front of the player.
	const FVector ViewForward = OwnerPawn->GetControlRotation().Vector().GetSafeNormal2D();

	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AtlantaInteractionFocus), false, OwnerPawn);
	MyWorld->OverlapMultiByChannel(Overlaps, PawnLocation, FQuat::Identity, ECC_AtlantaInteraction,
		FCollisionShape::MakeSphere(SearchRadius), QueryParams);

	UAtlantaInteractableComponent* BestCandidate = nullptr;
	double BestScore = -UE_BIG_NUMBER;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		UAtlantaInteractableComponent* Candidate = Cast<UAtlantaInteractableComponent>(Overlap.GetComponent());
		if (!Candidate || !Candidate->IsInteractionEnabled())
		{
			continue;
		}

		const FVector TargetLocation = Candidate->GetComponentLocation();
		const double Distance = FVector::Dist(PawnLocation, TargetLocation);
		if (Distance > Candidate->GetInteractionRange())
		{
			continue;
		}

		const FVector ToTarget = (TargetLocation - ViewLocation).GetSafeNormal2D();
		const double ViewDot = ToTarget.IsNearlyZero() ? 1.0 : FVector::DotProduct(ToTarget, ViewForward);
		if (ViewDot < MinViewDot || !HasLineOfSight(Candidate, ViewLocation))
		{
			continue;
		}

		// Prefer what the player looks at most directly; distance only breaks near-ties.
		const double Score = ViewDot - Distance / 10000.0;
		if (Score > BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

bool UAtlantaInteractorComponent::HasLineOfSight(const UAtlantaInteractableComponent* Interactable, const FVector& ViewLocation) const
{
	const UWorld* MyWorld = GetWorld();
	if (!MyWorld || !Interactable)
	{
		return false;
	}

	FHitResult SightHit;
	const FCollisionQueryParams SightParams(SCENE_QUERY_STAT(AtlantaInteractionSight), false, GetOwner());
	const bool bBlocked = MyWorld->LineTraceSingleByChannel(SightHit, ViewLocation, Interactable->GetComponentLocation(),
		ECC_Visibility, SightParams);

	// Hitting the interactable's own actor (e.g. the door panel the handle sits on) counts as visible.
	return !bBlocked || SightHit.GetActor() == Interactable->GetOwner();
}

bool UAtlantaInteractorComponent::ValidateRequest(const UAtlantaInteractableComponent* Interactable) const
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const UWorld* MyWorld = GetWorld();
	if (!OwnerPawn || !MyWorld || bInteractionBlocked || !IsValid(Interactable) || Interactable->GetWorld() != MyWorld)
	{
		return false;
	}

	if (!Interactable->IsInteractionEnabled())
	{
		UE_LOG(LogAtlantaInteraction, Verbose, TEXT("Rejected %s: interactable disabled"), *GetNameSafe(OwnerPawn));
		return false;
	}

	if (MyWorld->GetTimeSeconds() - LastAcceptedRequestTime < MinRequestInterval)
	{
		UE_LOG(LogAtlantaInteraction, Verbose, TEXT("Rejected %s: rate limited"), *GetNameSafe(OwnerPawn));
		return false;
	}

	const double Distance = FVector::Dist(OwnerPawn->GetActorLocation(), Interactable->GetComponentLocation());
	if (Distance > Interactable->GetInteractionRange() + ServerRangeTolerance)
	{
		UE_LOG(LogAtlantaInteraction, Verbose, TEXT("Rejected %s: out of range (%.0f cm)"), *GetNameSafe(OwnerPawn), Distance);
		return false;
	}

	if (!HasLineOfSight(Interactable, OwnerPawn->GetPawnViewLocation()))
	{
		UE_LOG(LogAtlantaInteraction, Verbose, TEXT("Rejected %s: no line of sight"), *GetNameSafe(OwnerPawn));
		return false;
	}

	return true;
}

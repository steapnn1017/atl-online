#include "AtlantaInteractableComponent.h"

#include "AtlantaInteractionLog.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

UAtlantaInteractableComponent::UAtlantaInteractableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	// Query-only sphere that answers the Interaction channel and nothing else:
	// players walk through it, cameras ignore it, traces for visibility pass it.
	InitSphereRadius(40.f);
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_AtlantaInteraction, ECR_Overlap);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	CanCharacterStepUpOn = ECB_No;

	PromptText = NSLOCTEXT("AtlantaInteraction", "DefaultPrompt", "Interact");
}

void UAtlantaInteractableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UAtlantaInteractableComponent, bInteractionEnabled);
}

void UAtlantaInteractableComponent::SetPromptText(const FText& NewPrompt)
{
	PromptText = NewPrompt;
}

void UAtlantaInteractableComponent::SetInteractionEnabled(bool bEnabled)
{
	const AActor* OwningActor = GetOwner();
	if (OwningActor && OwningActor->HasAuthority())
	{
		bInteractionEnabled = bEnabled;
	}
}

void UAtlantaInteractableComponent::ExecuteInteraction(APawn* InstigatorPawn)
{
	const AActor* OwningActor = GetOwner();
	if (!OwningActor || !OwningActor->HasAuthority() || !bInteractionEnabled)
	{
		return;
	}

	UE_LOG(LogAtlantaInteraction, Verbose, TEXT("%s interacted with %s"),
		*GetNameSafe(InstigatorPawn), *GetNameSafe(OwningActor));

	OnInteracted.Broadcast(this, InstigatorPawn);
}

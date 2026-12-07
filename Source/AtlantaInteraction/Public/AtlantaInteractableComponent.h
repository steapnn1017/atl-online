#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "AtlantaInteractableComponent.generated.h"

class APawn;
class UAtlantaInteractableComponent;

/** Trace channel reserved for interaction queries; named "Interaction" in Config/DefaultEngine.ini. */
inline constexpr ECollisionChannel ECC_AtlantaInteraction = ECC_GameTraceChannel1;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAtlantaInteractedSignature, UAtlantaInteractableComponent*, Interactable, APawn*, InstigatorPawn);

/**
 * A point on an actor that players can interact with (a door handle, a counter, a safe...).
 *
 * It is a small query-only sphere on the Interaction channel, so interactors find it with one
 * overlap query and nothing else collides with it. The interaction itself only runs on the
 * server, after UAtlantaInteractorComponent validated the request; owners react by binding
 * OnInteracted on the server.
 */
UCLASS(ClassGroup = (Atlanta), meta = (BlueprintSpawnableComponent))
class ATLANTAINTERACTION_API UAtlantaInteractableComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	UAtlantaInteractableComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Text for the HUD prompt, e.g. "Open door". Set locally on every machine by the owner. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetPromptText() const { return PromptText; }

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetPromptText(const FText& NewPrompt);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	float GetInteractionRange() const { return InteractionRange; }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsInteractionEnabled() const { return bInteractionEnabled; }

	/** Server only (replicated). Disabled interactables are skipped by interactors and rejected by the server. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Interaction")
	void SetInteractionEnabled(bool bEnabled);

	/** Server only: runs the interaction after the interactor validated the request. */
	void ExecuteInteraction(APawn* InstigatorPawn);

	/** Broadcast on the server when a validated interaction happens. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FAtlantaInteractedSignature OnInteracted;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	FText PromptText;

	/** Max distance (cm) from the interacting pawn's origin to this component. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "50.0", Units = "cm"))
	float InteractionRange = 220.f;

	UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "Interaction")
	bool bInteractionEnabled = true;
};

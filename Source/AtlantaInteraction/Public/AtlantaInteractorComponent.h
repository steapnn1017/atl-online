#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AtlantaInteractorComponent.generated.h"

class UAtlantaInteractableComponent;

/**
 * Gives a pawn the ability to interact with the world.
 *
 * Owning client: every few frames it picks the interactable the player is facing (the focus)
 * and sends ServerInteract when the player presses the interact key.
 * Server: every request is validated again (enabled, range, line of sight, rate limit) before
 * the interactable runs. The client's choice is only a suggestion.
 */
UCLASS(ClassGroup = (Atlanta), meta = (BlueprintSpawnableComponent))
class ATLANTAINTERACTION_API UAtlantaInteractorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAtlantaInteractorComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The interactable in focus. Only meaningful on the owning client; null when there is none. */
	UAtlantaInteractableComponent* GetFocusedInteractable() const { return FocusedInteractable.Get(); }

	/** Owning client: asks the server to interact with the current focus. */
	void TryInteract();

	/** Server: stops focus and interaction (e.g. while dead). Replicated to the owning client. */
	void SetInteractionBlocked(bool bBlocked);

	bool IsInteractionBlocked() const { return bInteractionBlocked; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void ServerInteract(UAtlantaInteractableComponent* Interactable);

	/** Radius (cm) around the pawn searched for interactables. Must exceed every interactable's range. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (Units = "cm"))
	float SearchRadius = 320.f;

	/** Minimum cosine between the view direction and the direction to a target (0.5 = within 60 degrees). */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float MinViewDot = 0.5f;

	/** Extra distance the server accepts on top of an interactable's range (latency, movement). */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (Units = "cm"))
	float ServerRangeTolerance = 80.f;

	/** Minimum time between two accepted requests from this pawn. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (Units = "s"))
	float MinRequestInterval = 0.25f;

private:
	UAtlantaInteractableComponent* FindBestInteractable() const;
	bool HasLineOfSight(const UAtlantaInteractableComponent* Interactable, const FVector& ViewLocation) const;
	bool ValidateRequest(const UAtlantaInteractableComponent* Interactable) const;

	UPROPERTY(Replicated)
	bool bInteractionBlocked = false;

	TWeakObjectPtr<UAtlantaInteractableComponent> FocusedInteractable;

	/** Server time of the last accepted request (rate limit). */
	double LastAcceptedRequestTime = -1000.0;
};

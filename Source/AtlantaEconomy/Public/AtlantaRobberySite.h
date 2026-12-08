#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaRobberySite.generated.h"

class APawn;
class UAtlantaInteractableComponent;

UENUM(BlueprintType)
enum class EAtlantaRobberyState : uint8
{
	Ready,
	InProgress,
	Cooldown
};

/**
 * Server-authoritative robbery point. One player can operate the register at a time; the server
 * checks that player is still present before paying, then applies wanted level and cooldown.
 */
UCLASS(NotPlaceable)
class ATLANTAECONOMY_API AAtlantaRobberySite : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaRobberySite();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	EAtlantaRobberyState GetRobberyState() const { return State; }
	float GetProgressFraction() const;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* Interactable, APawn* InstigatorPawn);

	UFUNCTION()
	void OnRep_State();

	void CompleteRobbery();
	void CancelRobbery();
	void FinishCooldown();
	void SetState(EAtlantaRobberyState NewState, double EndServerTime);
	void RefreshPrompt();

	UPROPERTY(VisibleAnywhere, Category = "Robbery")
	TObjectPtr<UAtlantaInteractableComponent> Interactable;

	UPROPERTY(EditDefaultsOnly, Category = "Robbery", meta = (ClampMin = "1", ClampMax = "120"))
	float ProgressSeconds = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "Robbery", meta = (ClampMin = "1", ClampMax = "3600"))
	float CooldownSeconds = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Robbery", meta = (ClampMin = "0", ClampMax = "100000"))
	int32 MinimumCashReward = 80;

	UPROPERTY(EditDefaultsOnly, Category = "Robbery", meta = (ClampMin = "0", ClampMax = "100000"))
	int32 MaximumCashReward = 180;

	UPROPERTY(EditDefaultsOnly, Category = "Robbery", meta = (ClampMin = "0", ClampMax = "5"))
	uint8 WantedLevelOnSuccess = 2;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EAtlantaRobberyState State = EAtlantaRobberyState::Ready;

	/** Server world time when the active progress or cooldown ends. */
	UPROPERTY(Replicated)
	double StateEndServerTime = 0.0;

	TWeakObjectPtr<APawn> ActiveRobber;
	FTimerHandle ProgressTimer;
	FTimerHandle CooldownTimer;
};

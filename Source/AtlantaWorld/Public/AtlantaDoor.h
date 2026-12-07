#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaDoor.generated.h"

class APawn;
class UAtlantaInteractableComponent;
class USceneComponent;
class UStaticMeshComponent;

UENUM()
enum class EAtlantaDoorStyle : uint8
{
	Glass,
	Metal
};

/**
 * A hinged door that players open and close through the interaction system.
 *
 * The server owns the state (OpenState: 0 closed, +1/-1 open away from whoever opened it) and
 * replicates it; every machine animates the swing locally, so no transforms are replicated.
 * An open door closes itself after a delay unless someone is standing in the doorway.
 *
 * The actor origin is the hinge at floor level. Closed, the panel spans local +Y (width) and
 * +Z (height); local +X is the door's front.
 */
UCLASS(NotPlaceable)
class ATLANTAWORLD_API AAtlantaDoor : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaDoor();

	static constexpr float DoorWidth = 100.f;
	static constexpr float DoorHeight = 215.f;
	static constexpr float DoorThickness = 5.f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Sets the look. Call between SpawnActorDeferred and FinishSpawning; replicated once, on spawn. */
	void SetDoorStyle(EAtlantaDoorStyle NewStyle) { Style = NewStyle; }

	bool IsOpen() const { return OpenState != 0; }

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* InteractedComponent, APawn* InstigatorPawn);

	UFUNCTION()
	void OnRep_OpenState();

	UFUNCTION()
	void OnRep_Style();

	/** Server only. */
	void SetOpenState(int8 NewState);
	/** Server only: closes the door unless a pawn stands in the doorway, in which case it retries. */
	void TryAutoClose();
	void ApplyStyle();
	float GetTargetYaw() const { return OpenState * OpenAngle; }

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UStaticMeshComponent> GlassInset;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UStaticMeshComponent> PushBar;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UAtlantaInteractableComponent> InteractPoint;

	UPROPERTY(ReplicatedUsing = OnRep_OpenState)
	int8 OpenState = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Style)
	EAtlantaDoorStyle Style = EAtlantaDoorStyle::Glass;

	UPROPERTY(EditDefaultsOnly, Category = "Door", meta = (Units = "deg"))
	float OpenAngle = 95.f;

	/** Interpolation speed of the swing (higher is snappier). */
	UPROPERTY(EditDefaultsOnly, Category = "Door")
	float SwingSpeed = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "Door", meta = (Units = "s"))
	float AutoCloseDelay = 6.f;

	float CurrentYaw = 0.f;
	FTimerHandle AutoCloseTimer;
};

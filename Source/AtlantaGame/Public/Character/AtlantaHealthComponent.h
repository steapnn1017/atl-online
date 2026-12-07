#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AtlantaHealthComponent.generated.h"

class UAtlantaHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAtlantaHealthChangedSignature, UAtlantaHealthComponent*, HealthComponent, float, NewHealth, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAtlantaDiedSignature, UAtlantaHealthComponent*, HealthComponent, AActor*, DamageCauser);

/**
 * Hit points owned by the server and replicated to everyone.
 *
 * Only the server changes health: ApplyDamage does nothing elsewhere. Clients learn about every
 * change, death included, from the replicated value. OnDied fires once per life on every
 * machine (the damage causer is only known on the server); a respawn is a new character with a
 * new component, so there is no revive path.
 */
UCLASS(ClassGroup = (Atlanta), meta = (BlueprintSpawnableComponent))
class ATLANTAGAME_API UAtlantaHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAtlantaHealthComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Clamped to the remaining health; returns the damage actually taken. */
	float ApplyDamage(float Amount, AActor* DamageCauser);

	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	float GetHealthFraction() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	bool IsDead() const { return Health <= 0.f; }

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FAtlantaHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FAtlantaDiedSignature OnDied;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRep_Health(float OldHealth);

	UPROPERTY(EditDefaultsOnly, Category = "Health", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	UPROPERTY(ReplicatedUsing = OnRep_Health)
	float Health = 100.f;
};

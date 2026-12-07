#include "Character/AtlantaHealthComponent.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UAtlantaHealthComponent::UAtlantaHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UAtlantaHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UAtlantaHealthComponent, Health);
}

void UAtlantaHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		Health = MaxHealth;
	}
}

float UAtlantaHealthComponent::ApplyDamage(float Amount, AActor* DamageCauser)
{
	const AActor* Owner = GetOwner();
	// The negated comparison also rejects NaN.
	if (!Owner || !Owner->HasAuthority() || IsDead() || !(Amount > 0.f))
	{
		return 0.f;
	}

	const float OldHealth = Health;
	Health = FMath::Max(0.f, Health - Amount);
	const float Taken = OldHealth - Health;

	// Replication notifies clients; the server (and a listen server's own player) hears it here.
	OnHealthChanged.Broadcast(this, Health, -Taken);
	if (IsDead())
	{
		OnDied.Broadcast(this, DamageCauser);
	}
	return Taken;
}

void UAtlantaHealthComponent::OnRep_Health(float OldHealth)
{
	OnHealthChanged.Broadcast(this, Health, Health - OldHealth);

	// Also covers players who join while this character is already dead.
	if (OldHealth > 0.f && Health <= 0.f)
	{
		OnDied.Broadcast(this, nullptr);
	}
}

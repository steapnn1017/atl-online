#include "AtlantaInventoryComponent.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr int32 MaxStackSize = 999;
}

UAtlantaInventoryComponent::UAtlantaInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UAtlantaInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UAtlantaInventoryComponent, Items, COND_OwnerOnly);
}

bool UAtlantaInventoryComponent::AddItem(FName ItemId, int32 Quantity)
{
	const AActor* ComponentOwner = GetOwner();
	if (!ComponentOwner || !ComponentOwner->HasAuthority() || ItemId.IsNone() || Quantity <= 0 || Quantity > MaxStackSize)
	{
		return false;
	}

	if (FAtlantaInventoryEntry* ExistingEntry = Items.FindByPredicate([ItemId](const FAtlantaInventoryEntry& Entry)
	{
		return Entry.ItemId == ItemId;
	}))
	{
		if (ExistingEntry->Quantity > MaxStackSize - Quantity)
		{
			return false;
		}
		ExistingEntry->Quantity += Quantity;
	}
	else
	{
		FAtlantaInventoryEntry& NewEntry = Items.AddDefaulted_GetRef();
		NewEntry.ItemId = ItemId;
		NewEntry.Quantity = Quantity;
	}

	GetOwner()->ForceNetUpdate();
	return true;
}

bool UAtlantaInventoryComponent::RemoveItem(FName ItemId, int32 Quantity)
{
	const AActor* ComponentOwner = GetOwner();
	if (!ComponentOwner || !ComponentOwner->HasAuthority() || ItemId.IsNone() || Quantity <= 0)
	{
		return false;
	}

	const int32 EntryIndex = Items.IndexOfByPredicate([ItemId](const FAtlantaInventoryEntry& Entry)
	{
		return Entry.ItemId == ItemId;
	});
	if (!Items.IsValidIndex(EntryIndex) || Items[EntryIndex].Quantity < Quantity)
	{
		return false;
	}

	Items[EntryIndex].Quantity -= Quantity;
	if (Items[EntryIndex].Quantity == 0)
	{
		Items.RemoveAt(EntryIndex);
	}
	GetOwner()->ForceNetUpdate();
	return true;
}

int32 UAtlantaInventoryComponent::GetItemCount(FName ItemId) const
{
	if (const FAtlantaInventoryEntry* Entry = Items.FindByPredicate([ItemId](const FAtlantaInventoryEntry& Candidate)
	{
		return Candidate.ItemId == ItemId;
	}))
	{
		return Entry->Quantity;
	}
	return 0;
}

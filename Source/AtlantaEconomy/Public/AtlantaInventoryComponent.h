#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AtlantaInventoryComponent.generated.h"

USTRUCT(BlueprintType)
struct ATLANTAECONOMY_API FAtlantaInventoryEntry
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	FName ItemId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 Quantity = 0;
};

/** Small replicated inventory. Mutations succeed only on the owning server. */
UCLASS(ClassGroup = (Atlanta), meta = (BlueprintSpawnableComponent))
class ATLANTAECONOMY_API UAtlantaInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAtlantaInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Rejects invalid IDs, non-positive amounts and stacks larger than 999. */
	bool AddItem(FName ItemId, int32 Quantity);
	/** Server only. Leaves inventory unchanged if the requested amount is unavailable. */
	bool RemoveItem(FName ItemId, int32 Quantity);
	bool ReplaceItemsFromServerSnapshot(const TArray<FAtlantaInventoryEntry>& NewItems);
	int32 GetItemCount(FName ItemId) const;
	const TArray<FAtlantaInventoryEntry>& GetItems() const { return Items; }

private:
	UPROPERTY(Replicated)
	TArray<FAtlantaInventoryEntry> Items;
};

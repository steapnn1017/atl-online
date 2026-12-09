#include "Vehicle/AtlantaVehicleSubsystem.h"

#include "AtlantaCitySubsystem.h"
#include "AtlantaGameLog.h"
#include "AtlantaLifestyleVendor.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Vehicle/AtlantaDrivableVehicle.h"

#define LOCTEXT_NAMESPACE "AtlantaVehicleSubsystem"

namespace
{
	/**
	 * The car kiosk stands on the centre divider of the surface parking lot in block (0, 3)
	 * (see UAtlantaCitySubsystem::SpawnLifestyleVendors). Its driving aisle runs north-south at
	 * this lot-local X, clear of the stalls, the light poles and the kiosk.
	 */
	constexpr double ParkAisleX = -725.0;
	/** Bays along the aisle, nearest to the kiosk first. The loaners take the ±2000 bays. */
	const double ParkBayOffsets[] = { 0.0, -1000.0, 1000.0, -2000.0, 2000.0, -3000.0, 3000.0 };
	constexpr int32 ParkLoanerBayA = 3;
	constexpr int32 ParkLoanerBayB = 4;
	/** Spawn height above the lot surface; the car drops onto the ground right after. */
	constexpr double ParkSpawnHeight = 80.0;
	/** Another car closer than this (cm) takes the bay. */
	constexpr double ParkBayClearance = 400.0;
	constexpr uint32 ParkPaintCount = 6;
}

bool UAtlantaVehicleSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAtlantaVehicleSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Clients get the cars through replication.
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	DeliveryHandle = AAtlantaLifestyleVendor::OnVehicleDeliveryRequested.AddUObject(this, &UAtlantaVehicleSubsystem::HandleVehicleDelivery);

	UAtlantaCitySubsystem* City = InWorld.GetSubsystem<UAtlantaCitySubsystem>();
	if (!City || !City->IsGeneratedCityMap())
	{
		return;
	}
	City->EnsureCityBuilt();

	const FAtlantaCityLayout& Layout = City->GetLayout();
	if (Layout.Rows < 1 || Layout.Cols < 4)
	{
		UE_LOG(LogAtlantaGame, Warning, TEXT("Vehicles: the city has no parking lot at block (0, 3); no cars parked."));
		return;
	}

	const FVector2D LotCenter = Layout.GetBlockCenter(0, 3);
	for (const double Offset : ParkBayOffsets)
	{
		// Parked along the aisle, nose to the east (+Y).
		ParkingBays.Add(FTransform(FRotator(0.f, 90.f, 0.f),
			FVector(LotCenter.X + ParkAisleX, LotCenter.Y + Offset, Layout.CurbHeight + ParkSpawnHeight)));
	}

	const FText LoanerName = LOCTEXT("LoanerCarName", "loaner car");
	SpawnVehicle(ParkingBays[ParkLoanerBayA], TEXT("loaner"), LoanerName, 2, nullptr);
	SpawnVehicle(ParkingBays[ParkLoanerBayB], TEXT("loaner"), LoanerName, 4, nullptr);
	UE_LOG(LogAtlantaGame, Log, TEXT("Vehicles: %d loaner cars parked."), Vehicles.Num());
}

void UAtlantaVehicleSubsystem::Deinitialize()
{
	AAtlantaLifestyleVendor::OnVehicleDeliveryRequested.Remove(DeliveryHandle);
	DeliveryHandle.Reset();
	Super::Deinitialize();
}

void UAtlantaVehicleSubsystem::HandleVehicleDelivery(APawn* Buyer, FName InVehicleId, const FText& InDisplayName)
{
	// The delegate is shared by every world (several play-in-editor windows); only handle our own.
	if (!IsValid(Buyer) || Buyer->GetWorld() != GetWorld() || ParkingBays.IsEmpty())
	{
		return;
	}
	APlayerState* BuyerState = Buyer->GetPlayerState();
	if (!BuyerState)
	{
		return;
	}

	// One delivered car per player: the earlier one goes, and so do empty cars of players who left.
	ForgetDestroyedVehicles();
	for (const TWeakObjectPtr<AAtlantaDrivableVehicle>& Tracked : Vehicles)
	{
		AAtlantaDrivableVehicle* Vehicle = Tracked.Get();
		if (Vehicle && !Vehicle->HasDriver() && (Vehicle->IsOwnedBy(BuyerState) || Vehicle->IsOwnerGone()))
		{
			Vehicle->Destroy();
		}
	}
	ForgetDestroyedVehicles();

	FTransform Bay;
	if (!FindFreeParkingBay(Bay))
	{
		// Ownership is already recorded, so the player can collect the car once a bay frees up.
		UE_LOG(LogAtlantaGame, Warning, TEXT("Vehicles: no free bay to deliver %s to %s."), *InVehicleId.ToString(), *BuyerState->GetPlayerName());
		return;
	}

	// Same paint for the same player and model every time it is collected.
	const uint32 PaintHash = GetTypeHash(InVehicleId) * 31u + static_cast<uint32>(BuyerState->GetPlayerId());
	const uint8 PaintStyle = static_cast<uint8>(PaintHash % ParkPaintCount);
	if (SpawnVehicle(Bay, InVehicleId, InDisplayName, PaintStyle, BuyerState))
	{
		UE_LOG(LogAtlantaGame, Log, TEXT("Vehicles: delivered %s to %s."), *InVehicleId.ToString(), *BuyerState->GetPlayerName());
	}
}

AAtlantaDrivableVehicle* UAtlantaVehicleSubsystem::SpawnVehicle(const FTransform& SpawnTransform, FName InVehicleId, const FText& InDisplayName,
	uint8 InStyle, APlayerState* InOwnerState)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AAtlantaDrivableVehicle* Vehicle = World->SpawnActorDeferred<AAtlantaDrivableVehicle>(AAtlantaDrivableVehicle::StaticClass(), SpawnTransform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Vehicle)
	{
		return nullptr;
	}

	Vehicle->ConfigureVehicle(InVehicleId, InDisplayName, InStyle, InOwnerState);
	Vehicle->FinishSpawning(SpawnTransform);
	Vehicle->SnapToGround();
	Vehicles.Add(Vehicle);
	return Vehicle;
}

bool UAtlantaVehicleSubsystem::FindFreeParkingBay(FTransform& OutTransform) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FCollisionObjectQueryParams Blockers;
	Blockers.AddObjectTypesToQuery(ECC_Pawn);
	Blockers.AddObjectTypesToQuery(ECC_Vehicle);
	const FCollisionShape BayShape = FCollisionShape::MakeBox(FVector(240.0, 110.0, 60.0));

	for (const FTransform& Bay : ParkingBays)
	{
		bool bTaken = false;
		for (const TWeakObjectPtr<AAtlantaDrivableVehicle>& Tracked : Vehicles)
		{
			const AAtlantaDrivableVehicle* Vehicle = Tracked.Get();
			if (Vehicle && FVector::Dist2D(Vehicle->GetActorLocation(), Bay.GetLocation()) < ParkBayClearance)
			{
				bTaken = true;
				break;
			}
		}

		// Nobody standing in the bay either.
		if (bTaken || World->OverlapAnyTestByObjectType(Bay.GetLocation(), Bay.GetRotation(), Blockers, BayShape))
		{
			continue;
		}

		OutTransform = Bay;
		return true;
	}
	return false;
}

void UAtlantaVehicleSubsystem::ForgetDestroyedVehicles()
{
	Vehicles.RemoveAll([](const TWeakObjectPtr<AAtlantaDrivableVehicle>& Tracked)
	{
		return !Tracked.IsValid();
	});
}

#undef LOCTEXT_NAMESPACE

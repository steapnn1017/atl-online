#include "AtlantaAmbientSubsystem.h"

#include "AtlantaAmbientLog.h"
#include "AtlantaAmbientSettings.h"
#include "AtlantaCityLayout.h"
#include "AtlantaCitySubsystem.h"
#include "AtlantaPedestrian.h"
#include "AtlantaTrafficVehicle.h"
#include "Engine/World.h"

namespace
{
	/** One lane of one street segment: where a car can start without touching another car. */
	struct FAmbientLaneSlot
	{
		FIntPoint From;
		int32 Heading = 0;
		int32 Lane = 0;
	};

	/** Neighbouring intersection per heading (0 north, 1 east, 2 south, 3 west); matches AAtlantaTrafficVehicle. */
	FIntPoint AmbientHeadingStep(int32 InHeading)
	{
		switch (InHeading & 3)
		{
		case 0:
			return FIntPoint(0, -1);
		case 1:
			return FIntPoint(1, 0);
		case 2:
			return FIntPoint(0, 1);
		default:
			return FIntPoint(-1, 0);
		}
	}
}

bool UAtlantaAmbientSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAtlantaAmbientSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Clients get cars and pedestrians through replication.
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	UAtlantaCitySubsystem* CitySubsystem = InWorld.GetSubsystem<UAtlantaCitySubsystem>();
	if (!CitySubsystem || !CitySubsystem->IsGeneratedCityMap())
	{
		return;
	}
	// Subsystems begin play in no fixed order; building twice is a no-op.
	CitySubsystem->EnsureCityBuilt();
	if (!CitySubsystem->IsCityBuilt())
	{
		UE_LOG(LogAtlantaAmbient, Warning, TEXT("The city was not built, so no traffic or pedestrians were spawned."));
		return;
	}

	const FAtlantaCityLayout& CityLayout = CitySubsystem->GetLayout();
	const UAtlantaAmbientSettings* Settings = GetDefault<UAtlantaAmbientSettings>();
	if (Settings->bSpawnTraffic)
	{
		SpawnTraffic(InWorld, CityLayout, Settings->TrafficVehicleCount, Settings->TrafficCruiseSpeed);
	}
	if (Settings->bSpawnPedestrians)
	{
		SpawnPedestrians(InWorld, CityLayout, Settings->PedestrianCount);
	}

	UE_LOG(LogAtlantaAmbient, Log, TEXT("Ambient life: %d cars, %d pedestrians."), SpawnedVehicles, SpawnedPedestrians);
}

void UAtlantaAmbientSubsystem::SpawnTraffic(UWorld& TargetWorld, const FAtlantaCityLayout& CityLayout, int32 Count, float CruiseSpeed)
{
	// Every lane of every street segment inside the grid, in a seeded shuffle. Each car takes its own
	// lane slot, so no two cars start on top of each other.
	TArray<FAmbientLaneSlot> Slots;
	for (int32 NorthSouthIndex = 0; NorthSouthIndex <= CityLayout.Cols; ++NorthSouthIndex)
	{
		for (int32 EastWestIndex = 0; EastWestIndex <= CityLayout.Rows; ++EastWestIndex)
		{
			const FIntPoint From(NorthSouthIndex, EastWestIndex);
			for (int32 SlotHeading = 0; SlotHeading < 4; ++SlotHeading)
			{
				const FIntPoint To = From + AmbientHeadingStep(SlotHeading);
				if (To.X < 0 || To.X > CityLayout.Cols || To.Y < 0 || To.Y > CityLayout.Rows)
				{
					continue;
				}
				for (int32 SlotLane = 0; SlotLane < 2; ++SlotLane)
				{
					FAmbientLaneSlot& Slot = Slots.AddDefaulted_GetRef();
					Slot.From = From;
					Slot.Heading = SlotHeading;
					Slot.Lane = SlotLane;
				}
			}
		}
	}

	FRandomStream Rng(CityLayout.Seed + 503);
	for (int32 Index = Slots.Num() - 1; Index > 0; --Index)
	{
		Slots.Swap(Index, Rng.RandRange(0, Index));
	}

	const int32 CarCount = FMath::Min(Count, Slots.Num());
	for (int32 Index = 0; Index < CarCount; ++Index)
	{
		const FAmbientLaneSlot& Slot = Slots[Index];
		const float Fraction = Rng.FRandRange(0.1f, 0.8f);
		const uint8 Style = static_cast<uint8>(Rng.RandRange(0, AAtlantaTrafficVehicle::StyleCount - 1));

		AAtlantaTrafficVehicle* Vehicle = TargetWorld.SpawnActorDeferred<AAtlantaTrafficVehicle>(AAtlantaTrafficVehicle::StaticClass(),
			FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Vehicle)
		{
			continue;
		}

		const FTransform SpawnTransform = Vehicle->InitRoute(CityLayout, Slot.From, Slot.Heading, Slot.Lane,
			Fraction, CityLayout.Seed * 31 + Index * 7919, Style, CruiseSpeed);
		Vehicle->FinishSpawning(SpawnTransform);
		++SpawnedVehicles;
	}
}

void UAtlantaAmbientSubsystem::SpawnPedestrians(UWorld& TargetWorld, const FAtlantaCityLayout& CityLayout, int32 Count)
{
	if (CityLayout.Rows <= 0 || CityLayout.Cols <= 0)
	{
		return;
	}

	FRandomStream Rng(CityLayout.Seed + 719);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Draw every value first so the sequence does not depend on whether a spawn succeeds.
		const int32 Row = Rng.RandRange(0, CityLayout.Rows - 1);
		const int32 Col = Rng.RandRange(0, CityLayout.Cols - 1);
		const int32 Side = Rng.RandRange(0, 3);
		const float Fraction = Rng.FRandRange(0.1f, 0.9f);
		const bool bWalkClockwise = Rng.FRand() < 0.5f;
		const uint8 PedestrianLook = static_cast<uint8>(Rng.RandRange(0, AAtlantaPedestrian::LookCount - 1));

		AAtlantaPedestrian* Pedestrian = TargetWorld.SpawnActorDeferred<AAtlantaPedestrian>(AAtlantaPedestrian::StaticClass(),
			FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Pedestrian)
		{
			continue;
		}

		const FVector SpawnLocation = Pedestrian->InitWalk(CityLayout, Row, Col, Side, Fraction, bWalkClockwise,
			CityLayout.Seed * 17 + Index * 104729, PedestrianLook);
		Pedestrian->FinishSpawning(FTransform(SpawnLocation));
		++SpawnedPedestrians;
	}
}

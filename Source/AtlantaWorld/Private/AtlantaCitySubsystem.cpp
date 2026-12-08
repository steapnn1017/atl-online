#include "AtlantaCitySubsystem.h"

#include "AtlantaCityActor.h"
#include "AtlantaCitySettings.h"
#include "AtlantaCriminalContractPoint.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaLifestyleVendor.h"
#include "AtlantaSkyRig.h"
#include "AtlantaWorldClock.h"
#include "AtlantaWorldLog.h"
#include "Builders/AtlantaCityBuilder.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/PlatformTime.h"
#include "Misc/PackageName.h"

UAtlantaCitySubsystem* UAtlantaCitySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* ContextWorld = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return ContextWorld ? ContextWorld->GetSubsystem<UAtlantaCitySubsystem>() : nullptr;
}

bool UAtlantaCitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAtlantaCitySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Servers normally built the city already in AAtlantaGameMode::InitGame; clients build it here.
	EnsureCityBuilt();
}

bool UAtlantaCitySubsystem::IsGeneratedCityMap() const
{
	const UWorld* MyWorld = GetWorld();
	if (!MyWorld)
	{
		return false;
	}

	// PIE worlds live in packages like /Engine/Maps/UEDPIE_0_Entry.
	const FString MapPackage = UWorld::RemovePIEPrefix(MyWorld->GetPackage()->GetName());
	for (const FString& ConfiguredMap : GetDefault<UAtlantaCitySettings>()->GeneratedCityMaps)
	{
		if (FPackageName::ObjectPathToPackageName(ConfiguredMap).Equals(MapPackage, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

void UAtlantaCitySubsystem::EnsureCityBuilt()
{
	UWorld* MyWorld = GetWorld();
	if (bCityBuilt || !MyWorld || !IsGeneratedCityMap())
	{
		return;
	}
	bCityBuilt = true;

	const double StartSeconds = FPlatformTime::Seconds();
	const ENetMode WorldNetMode = MyWorld->GetNetMode();
	const bool bDedicatedServer = WorldNetMode == NM_DedicatedServer;
	const bool bHasAuthority = WorldNetMode != NM_Client;

	CityLayout = FAtlantaCityLayout::MakeDowntown();

	// Same name on every machine, and flagged as a startup actor, so the city and its
	// net-addressable components resolve by path name over the network (movement bases).
	FActorSpawnParameters CityParams;
	CityParams.Name = TEXT("AtlantaCity");
	CityParams.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Required_ErrorAndReturnNull;
	CityParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CityActor = MyWorld->SpawnActor<AAtlantaCityActor>(AAtlantaCityActor::StaticClass(), FTransform::Identity, CityParams);
	if (!CityActor)
	{
		UE_LOG(LogAtlantaWorld, Error, TEXT("Could not spawn the city actor; no city was generated."));
		return;
	}
	CityActor->bNetStartup = true;
	CityActor->SetVisualsEnabled(!bDedicatedServer);

	FAtlantaCityBuilder Builder(*MyWorld, *CityActor, CityLayout, bHasAuthority);
	Builder.Build();
	MinimapData = Builder.GetMinimapData();
	CityActor->FinishBuild();

	if (bHasAuthority)
	{
		SpawnPlayerStarts(*MyWorld);
		SpawnClock(*MyWorld);
		SpawnLifestyleVendors(*MyWorld);
		SpawnCriminalContractPoints(*MyWorld);
	}
	if (!bDedicatedServer)
	{
		SpawnSkyRig(*MyWorld);
	}

	UE_LOG(LogAtlantaWorld, Log, TEXT("Generated district '%s' (%s) in %.1f ms"),
		*CityLayout.DistrictName,
		bDedicatedServer ? TEXT("dedicated server") : (bHasAuthority ? TEXT("authority") : TEXT("client")),
		(FPlatformTime::Seconds() - StartSeconds) * 1000.0);
}

FAtlantaLocationInfo UAtlantaCitySubsystem::DescribeLocation(const FVector& WorldLocation) const
{
	return bCityBuilt ? CityLayout.DescribeLocation(WorldLocation) : FAtlantaLocationInfo();
}

void UAtlantaCitySubsystem::SpawnPlayerStarts(UWorld& TargetWorld) const
{
	FActorSpawnParameters StartParams;
	StartParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (const FTransform& SpawnPoint : CityLayout.SpawnPoints)
	{
		TargetWorld.SpawnActor<APlayerStart>(APlayerStart::StaticClass(), SpawnPoint, StartParams);
	}
}

void UAtlantaCitySubsystem::SpawnSkyRig(UWorld& TargetWorld)
{
	FActorSpawnParameters RigParams;
	RigParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	SkyRig = TargetWorld.SpawnActor<AAtlantaSkyRig>(AAtlantaSkyRig::StaticClass(), FTransform::Identity, RigParams);
}

void UAtlantaCitySubsystem::SpawnClock(UWorld& TargetWorld)
{
	FActorSpawnParameters ClockParams;
	ClockParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Registers itself in BeginPlay, like the replicated copies on clients.
	if (!TargetWorld.SpawnActor<AAtlantaWorldClock>(AAtlantaWorldClock::StaticClass(), FTransform::Identity, ClockParams))
	{
		UE_LOG(LogAtlantaWorld, Error, TEXT("Could not spawn the world clock; time of day stays at the configured start."));
	}
}

void UAtlantaCitySubsystem::SpawnLifestyleVendors(UWorld& TargetWorld) const
{
	const FVector2D ParkingLotCenter = CityLayout.GetBlockCenter(0, 3) + FVector2D(-1800.0, 0.0);
	const FVector2D ShopFront = CityLayout.GetBlockCenter(1, 0) + FVector2D(1450.0, 3100.0);
	const FVector2D PlazaEdge = CityLayout.GetBlockCenter(0, 1) + FVector2D(3500.0, 0.0);

	const auto SpawnVendor = [&TargetWorld](const FVector2D& XY, EAtlantaLifestyleCategory Category,
		FName ItemId, const FText& DisplayName, int64 Price)
	{
		const FTransform VendorTransform(FRotator(0.f, 90.f, 0.f), FVector(XY, 115.0));
		AAtlantaLifestyleVendor* Vendor = TargetWorld.SpawnActorDeferred<AAtlantaLifestyleVendor>(
			AAtlantaLifestyleVendor::StaticClass(), VendorTransform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Vendor)
		{
			Vendor->ConfigureOffer(Category, ItemId, DisplayName, Price);
			Vendor->FinishSpawning(VendorTransform);
		}
	};

	SpawnVendor(ParkingLotCenter, EAtlantaLifestyleCategory::Vehicle, TEXT("peachline_sedan"),
		FText::FromString(TEXT("Peachline S4")), 12000);
	SpawnVendor(ShopFront, EAtlantaLifestyleCategory::Clothing, TEXT("atlanta_heritage_jacket"),
		FText::FromString(TEXT("Peach State jacket")), 350);
	SpawnVendor(PlazaEdge, EAtlantaLifestyleCategory::Property, TEXT("downtown_studio_01"),
		FText::FromString(TEXT("Downtown studio")), 40000);
}

void UAtlantaCitySubsystem::SpawnCriminalContractPoints(UWorld& TargetWorld) const
{
	const UAtlantaCitySettings* CitySettings = GetDefault<UAtlantaCitySettings>();
	TSet<FName> SpawnedContractIds;
	const auto IsSafeContractIdentifier = [](const FName Identifier)
	{
		if (Identifier.IsNone())
		{
			return false;
		}
		const FString IdentifierText = Identifier.ToString();
		if (IdentifierText.IsEmpty() || IdentifierText.Len() > 64)
		{
			return false;
		}
		for (const TCHAR Character : IdentifierText)
		{
			const bool bAllowed = (Character >= TEXT('A') && Character <= TEXT('Z')) ||
				(Character >= TEXT('a') && Character <= TEXT('z')) ||
				(Character >= TEXT('0') && Character <= TEXT('9')) ||
				Character == TEXT('_') || Character == TEXT('-') || Character == TEXT('.');
			if (!bAllowed)
			{
				return false;
			}
		}
		return true;
	};
	for (const FAtlantaCriminalContractDefinition& ContractDefinition : CitySettings->CriminalContracts)
	{
		if (!IsSafeContractIdentifier(ContractDefinition.ContractId) ||
			!IsSafeContractIdentifier(ContractDefinition.ContrabandItemId) ||
			SpawnedContractIds.Contains(ContractDefinition.ContractId) ||
			ContractDefinition.DisplayName.IsEmpty() || ContractDefinition.CashReward <= 0 ||
			ContractDefinition.ReputationReward <= 0 || ContractDefinition.RequiredReputation < 0 ||
			ContractDefinition.WantedLevel > 5)
		{
			UE_LOG(LogAtlantaWorld, Warning, TEXT("Skipping invalid criminal contract configuration '%s'."),
				*ContractDefinition.ContractId.ToString());
			continue;
		}
		SpawnedContractIds.Add(ContractDefinition.ContractId);

		const auto SpawnPoint = [&TargetWorld, &ContractDefinition](const FVector& Location, const bool bDropOff)
		{
			const FTransform PointTransform(FRotator::ZeroRotator, Location);
			AAtlantaCriminalContractPoint* ContractPoint = TargetWorld.SpawnActorDeferred<AAtlantaCriminalContractPoint>(
				AAtlantaCriminalContractPoint::StaticClass(), PointTransform, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (ContractPoint)
			{
				ContractPoint->ConfigureContract(ContractDefinition.ContractId, ContractDefinition.ContrabandItemId,
					ContractDefinition.DisplayName, ContractDefinition.RequiredReputation,
					ContractDefinition.CashReward, ContractDefinition.ReputationReward,
					ContractDefinition.WantedLevel, bDropOff);
				ContractPoint->FinishSpawning(PointTransform);
			}
		};

		SpawnPoint(ContractDefinition.PickupLocation, false);
		SpawnPoint(ContractDefinition.DropOffLocation, true);
	}
}

void UAtlantaCitySubsystem::RegisterClock(AAtlantaWorldClock* InClock)
{
	Clock = InClock;
}

float UAtlantaCitySubsystem::GetTimeOfDay() const
{
	if (const AAtlantaWorldClock* ActiveClock = Clock.Get())
	{
		return ActiveClock->GetTimeOfDay();
	}

	const UAtlantaCitySettings* Settings = GetDefault<UAtlantaCitySettings>();
	return AAtlantaWorldClock::EvaluateTimeOfDay(Settings->StartTimeOfDay, 0.0, Settings->DayLengthMinutes * 60.f,
		AAtlantaWorldClock::GetServerTime(GetWorld()));
}

void UAtlantaCitySubsystem::SetTimeOfDay(float Hours)
{
	AAtlantaWorldClock* ActiveClock = Clock.Get();
	if (ActiveClock && ActiveClock->HasAuthority())
	{
		ActiveClock->SetTimeOfDay(Hours);
	}
}

#include "AtlantaCityActor.h"

#include "AtlantaCitySubsystem.h"
#include "AtlantaWorldLog.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	enum class EAtlantaShape : uint8
	{
		Cube,
		Cylinder,
		Sphere
	};

	/** Engine basic shapes are 100 cm across with the pivot at their center. */
	constexpr double ShapeSize = 100.0;

	uint32 MakeKey(EAtlantaShape Shape, EAtlantaSurface Surface, EAtlantaCollision Collision)
	{
		return static_cast<uint32>(Shape) | (static_cast<uint32>(Surface) << 8) | (static_cast<uint32>(Collision) << 16);
	}
}

AAtlantaCityActor::AAtlantaCityActor()
{
	// Ticks only where visuals exist (enabled in FinishBuild), ten times a second is plenty for
	// lamps and a clock measured in game minutes.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickInterval = 0.1f;
	bReplicates = false;
	SetCanBeDamaged(false);

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SceneRoot->SetMobility(EComponentMobility::Static);
	RootComponent = SceneRoot;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CubeMesh = CubeFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	SphereMesh = SphereFinder.Object;
}

void AAtlantaCityActor::AddBox(EAtlantaSurface Surface, const FVector& Center, const FVector& Size, EAtlantaCollision Collision)
{
	AddRotatedBox(Surface, Center, Size, FQuat::Identity, Collision);
}

void AAtlantaCityActor::AddRotatedBox(EAtlantaSurface Surface, const FVector& Center, const FVector& Size, const FQuat& Rotation, EAtlantaCollision Collision)
{
	if (ShouldSkip(Collision) || Size.GetMin() <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	AddInstance(MakeKey(EAtlantaShape::Cube, Surface, Collision), FTransform(Rotation, Center, Size / ShapeSize));
}

void AAtlantaCityActor::AddCylinder(EAtlantaSurface Surface, const FVector& BaseCenter, float Radius, float Height, EAtlantaCollision Collision)
{
	if (ShouldSkip(Collision) || Radius <= UE_KINDA_SMALL_NUMBER || Height <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	const FVector Scale(2.0 * Radius / ShapeSize, 2.0 * Radius / ShapeSize, Height / ShapeSize);
	AddInstance(MakeKey(EAtlantaShape::Cylinder, Surface, Collision),
		FTransform(FQuat::Identity, BaseCenter + FVector(0.0, 0.0, Height * 0.5), Scale));
}

void AAtlantaCityActor::AddSphere(EAtlantaSurface Surface, const FVector& Center, float Radius, EAtlantaCollision Collision)
{
	if (ShouldSkip(Collision) || Radius <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	AddInstance(MakeKey(EAtlantaShape::Sphere, Surface, Collision),
		FTransform(FQuat::Identity, Center, FVector(2.0 * Radius / ShapeSize)));
}

void AAtlantaCityActor::AddInstance(uint32 Key, const FTransform& InstanceTransform)
{
	PendingInstances.FindOrAdd(Key).Add(InstanceTransform);
}

void AAtlantaCityActor::AddSign(const FString& Text, const FVector& Location, float Yaw, float WorldSize, const FColor& Color)
{
	if (!bVisualsEnabled)
	{
		return;
	}

	UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
	Label->SetMobility(EComponentMobility::Static);
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(WorldSize);
	Label->SetTextRenderColor(Color);
	Label->SetText(FText::FromString(Text));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCastShadow(false);
	Label->RegisterComponent();
	++SignCount;
}

void AAtlantaCityActor::AddLight(const FVector& Location, float Lumens, const FLinearColor& Color, float AttenuationRadius)
{
	if (!bVisualsEnabled)
	{
		return;
	}

	// Movable: the project has no baked lighting (Lumen only). No shadows keeps interiors cheap.
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetRelativeLocation(Location);
	Lamp->SetIntensityUnits(ELightUnits::Lumens);
	Lamp->SetIntensity(Lumens);
	Lamp->SetLightColor(Color);
	Lamp->SetAttenuationRadius(AttenuationRadius);
	Lamp->SetCastShadows(false);
	Lamp->RegisterComponent();
	++LightCount;
}

void AAtlantaCityActor::AddStreetLight(const FVector& Location, float Lumens, const FLinearColor& Color, float AttenuationRadius)
{
	if (!bVisualsEnabled)
	{
		return;
	}

	USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetRelativeLocationAndRotation(Location, FRotator(-90.f, 0.f, 0.f));
	Lamp->SetIntensityUnits(ELightUnits::Lumens);
	Lamp->SetIntensity(0.f);
	Lamp->SetLightColor(Color);
	Lamp->SetAttenuationRadius(AttenuationRadius);
	Lamp->SetInnerConeAngle(35.f);
	Lamp->SetOuterConeAngle(70.f);
	Lamp->SetCastShadows(false);
	Lamp->SetVisibility(false);
	Lamp->RegisterComponent();

	StreetLights.Add(Lamp);
	StreetLightLumens.Add(Lumens);
	++LightCount;
}

void AAtlantaCityActor::AddPawnBlocker(const FVector& Center, const FVector& Size)
{
	const FName BlockerName(*FString::Printf(TEXT("PawnBlocker_%d"), BlockerCount++));
	UBoxComponent* Blocker = NewObject<UBoxComponent>(this, BlockerName);
	Blocker->SetMobility(EComponentMobility::Static);
	Blocker->SetupAttachment(RootComponent);
	Blocker->SetNetAddressable();
	Blocker->SetRelativeLocation(Center);
	Blocker->SetBoxExtent(Size * 0.5, false);
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Blocker->SetCollisionObjectType(ECC_WorldStatic);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->RegisterComponent();
}

void AAtlantaCityActor::FinishBuild()
{
	UMaterialInterface* BaseMaterial = bVisualsEnabled ? AtlantaSurfaces::LoadBaseMaterial() : nullptr;
	SurfaceMaterials.SetNum(static_cast<int32>(EAtlantaSurface::Count));

	// Sorted keys: component creation order and names never depend on map iteration order,
	// which keeps component names identical on every machine.
	TArray<uint32> Keys;
	PendingInstances.GetKeys(Keys);
	Keys.Sort();

	int32 ComponentCount = 0;
	for (const uint32 Key : Keys)
	{
		const TArray<FTransform>& Transforms = PendingInstances[Key];
		const EAtlantaShape Shape = static_cast<EAtlantaShape>(Key & 0xFF);
		const EAtlantaSurface Surface = static_cast<EAtlantaSurface>((Key >> 8) & 0xFF);
		const EAtlantaCollision Collision = static_cast<EAtlantaCollision>((Key >> 16) & 0xFF);

		UStaticMesh* ShapeMesh = CubeMesh.Get();
		if (Shape == EAtlantaShape::Cylinder)
		{
			ShapeMesh = CylinderMesh.Get();
		}
		else if (Shape == EAtlantaShape::Sphere)
		{
			ShapeMesh = SphereMesh.Get();
		}

		const FName ComponentName(*FString::Printf(TEXT("ISM_%06X"), Key));
		UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this, ComponentName);
		Instances->SetMobility(EComponentMobility::Static);
		Instances->SetupAttachment(RootComponent);
		Instances->SetNetAddressable();
		Instances->SetStaticMesh(ShapeMesh);

		switch (Collision)
		{
		case EAtlantaCollision::None:
			Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Instances->SetCanEverAffectNavigation(false);
			break;
		case EAtlantaCollision::Solid:
			Instances->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			break;
		case EAtlantaCollision::Prop:
			Instances->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Instances->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			break;
		}

		const FAtlantaSurfaceLook& Look = AtlantaSurfaces::GetLook(Surface);
		Instances->SetCastShadow(Look.bCastShadow);
		if (Look.CullDistance > 0.f)
		{
			Instances->SetCullDistances(FMath::RoundToInt(Look.CullDistance * 0.8f), FMath::RoundToInt(Look.CullDistance));
		}

		if (BaseMaterial)
		{
			TObjectPtr<UMaterialInstanceDynamic>& SurfaceInstance = SurfaceMaterials[static_cast<int32>(Surface)];
			if (!SurfaceInstance)
			{
				SurfaceInstance = AtlantaSurfaces::CreateMaterial(BaseMaterial, this, Surface);
			}
			Instances->SetMaterial(0, SurfaceInstance.Get());
		}

		// Instances are added before registration so render and physics state are built once.
		Instances->AddInstances(Transforms, false);
		Instances->RegisterComponent();

		TotalInstances += Transforms.Num();
		++ComponentCount;
	}

	PendingInstances.Empty();

	UE_LOG(LogAtlantaWorld, Log, TEXT("City geometry: %d instances in %d components, %d signs, %d lights, %d blockers (%s)"),
		TotalInstances, ComponentCount, SignCount, LightCount, BlockerCount,
		bVisualsEnabled ? TEXT("full") : TEXT("collision only"));

	if (bVisualsEnabled)
	{
		SetActorTickEnabled(true);
	}
}

void AAtlantaCityActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this);
	if (!CitySubsystem)
	{
		return;
	}

	ApplyNightAmount(AtlantaSky::GetNightAmount(CitySubsystem->GetTimeOfDay()));
	ApplySignalPhase(AtlantaSignals::Evaluate(AAtlantaWorldClock::GetServerTime(GetWorld())).Phase);
}

UMaterialInstanceDynamic* AAtlantaCityActor::GetSurfaceMaterial(EAtlantaSurface Surface) const
{
	const int32 Index = static_cast<int32>(Surface);
	return SurfaceMaterials.IsValidIndex(Index) ? SurfaceMaterials[Index].Get() : nullptr;
}

UMaterialInstanceDynamic* AAtlantaCityActor::FindOrCreateSurfaceMaterial(EAtlantaSurface Surface)
{
	const int32 Index = static_cast<int32>(Surface);
	if (!bVisualsEnabled || Index < 0 || Index >= static_cast<int32>(EAtlantaSurface::Count))
	{
		return nullptr;
	}

	if (SurfaceMaterials.Num() < static_cast<int32>(EAtlantaSurface::Count))
	{
		SurfaceMaterials.SetNum(static_cast<int32>(EAtlantaSurface::Count));
	}

	TObjectPtr<UMaterialInstanceDynamic>& SurfaceInstance = SurfaceMaterials[Index];
	if (!SurfaceInstance)
	{
		UMaterialInterface* BaseMaterial = AtlantaSurfaces::LoadBaseMaterial();
		if (!BaseMaterial)
		{
			return nullptr;
		}
		SurfaceInstance = AtlantaSurfaces::CreateMaterial(BaseMaterial, this, Surface);

		// The night blend is only re-applied when the time of day moves, so catch up now.
		if (AppliedNightAmount >= 0.f && AtlantaSurfaces::GetLook(Surface).ReactsToNight())
		{
			AtlantaSurfaces::ApplyNight(SurfaceInstance.Get(), Surface, AppliedNightAmount);
		}
	}
	return SurfaceInstance.Get();
}

void AAtlantaCityActor::ApplyNightAmount(float NightAmount)
{
	if (AppliedNightAmount >= 0.f && FMath::Abs(NightAmount - AppliedNightAmount) < 0.005f)
	{
		return;
	}
	AppliedNightAmount = NightAmount;

	for (int32 SurfaceIndex = 0; SurfaceIndex < SurfaceMaterials.Num(); ++SurfaceIndex)
	{
		const EAtlantaSurface Surface = static_cast<EAtlantaSurface>(SurfaceIndex);
		if (SurfaceMaterials[SurfaceIndex] && AtlantaSurfaces::GetLook(Surface).ReactsToNight())
		{
			AtlantaSurfaces::ApplyNight(SurfaceMaterials[SurfaceIndex].Get(), Surface, NightAmount);
		}
	}

	const bool bLampsOn = NightAmount > 0.02f;
	for (int32 LightIndex = 0; LightIndex < StreetLights.Num(); ++LightIndex)
	{
		if (USpotLightComponent* Lamp = StreetLights[LightIndex].Get())
		{
			Lamp->SetVisibility(bLampsOn);
			Lamp->SetIntensity(StreetLightLumens[LightIndex] * NightAmount);
		}
	}
}

void AAtlantaCityActor::ApplySignalPhase(EAtlantaSignalPhase Phase)
{
	const int32 PhaseIndex = static_cast<int32>(Phase);
	if (PhaseIndex == AppliedSignalPhase)
	{
		return;
	}
	AppliedSignalPhase = PhaseIndex;

	FAtlantaSignalState State;
	State.Phase = Phase;

	using S = EAtlantaSurface;
	for (const bool bNorthSouth : { true, false })
	{
		const bool bGreen = State.IsGreen(bNorthSouth);
		const bool bAmber = State.IsAmber(bNorthSouth);
		AtlantaSurfaces::ApplyLamp(GetSurfaceMaterial(bNorthSouth ? S::SignalNorthSouthRed : S::SignalEastWestRed), S::TrafficRed, S::TrafficRedOff, !bGreen && !bAmber);
		AtlantaSurfaces::ApplyLamp(GetSurfaceMaterial(bNorthSouth ? S::SignalNorthSouthAmber : S::SignalEastWestAmber), S::TrafficAmber, S::TrafficAmberOff, bAmber);
		AtlantaSurfaces::ApplyLamp(GetSurfaceMaterial(bNorthSouth ? S::SignalNorthSouthGreen : S::SignalEastWestGreen), S::TrafficGreen, S::TrafficGreenOff, bGreen);
	}
}

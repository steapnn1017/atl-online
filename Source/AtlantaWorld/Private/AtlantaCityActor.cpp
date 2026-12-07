#include "AtlantaCityActor.h"

#include "AtlantaWorldLog.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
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
	PrimaryActorTick.bCanEverTick = false;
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
	TMap<uint8, UMaterialInstanceDynamic*> MaterialsBySurface;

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
			UMaterialInstanceDynamic*& SurfaceInstance = MaterialsBySurface.FindOrAdd(static_cast<uint8>(Surface));
			if (!SurfaceInstance)
			{
				SurfaceInstance = AtlantaSurfaces::CreateMaterial(BaseMaterial, this, Surface);
			}
			Instances->SetMaterial(0, SurfaceInstance);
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
}

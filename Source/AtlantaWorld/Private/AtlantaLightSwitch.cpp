#include "AtlantaLightSwitch.h"

#include "AtlantaInteractableComponent.h"
#include "AtlantaSurfaces.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AtlantaLightSwitch"

namespace
{
	/** Rocker offset up (on) or down (off) on the plate, in cm. */
	constexpr double RockerTravel = 1.5;
	/** Light colour of every interior: warm white. */
	const FLinearColor RoomLightColor(1.f, 0.95f, 0.88f);
}

AAtlantaLightSwitch::AAtlantaLightSwitch()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(false);
	// Lit windows are visible down the street; keep the state relevant well beyond the default 150 m.
	SetNetCullDistanceSquared(FMath::Square(40000.f));

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	const double CubeSize = 100.0;

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(SceneRoot);
	Plate->SetStaticMesh(CubeFinder.Object);
	Plate->SetRelativeLocation(FVector(0.6, 0.0, 0.0));
	Plate->SetRelativeScale3D(FVector(1.2, 8.0, 12.0) / CubeSize);
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plate->SetCanEverAffectNavigation(false);
	Plate->SetCastShadow(false);

	Rocker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rocker"));
	Rocker->SetupAttachment(SceneRoot);
	Rocker->SetStaticMesh(CubeFinder.Object);
	Rocker->SetRelativeLocation(FVector(1.6, 0.0, RockerTravel));
	Rocker->SetRelativeScale3D(FVector(1.2, 2.5, 4.0) / CubeSize);
	Rocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rocker->SetCanEverAffectNavigation(false);
	Rocker->SetCastShadow(false);

	InteractPoint = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("InteractPoint"));
	InteractPoint->SetupAttachment(SceneRoot);
	InteractPoint->SetRelativeLocation(FVector(10.0, 0.0, 0.0));
	InteractPoint->SetPromptText(LOCTEXT("LightsOff", "Turn lights off"));
}

void AAtlantaLightSwitch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AAtlantaLightSwitch, RoomLights, COND_InitialOnly);
	DOREPLIFETIME(AAtlantaLightSwitch, bLightsOn);
}

void AAtlantaLightSwitch::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() != NM_DedicatedServer)
	{
		UMaterialInterface* BaseMaterial = AtlantaSurfaces::LoadBaseMaterial();
		Plate->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::SwitchPlate));
		Rocker->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::SwitchPlate));
		CreateRoomLights();
	}
	ApplyLightState();

	if (HasAuthority())
	{
		InteractPoint->OnInteracted.AddDynamic(this, &AAtlantaLightSwitch::HandleInteracted);
	}
}

void AAtlantaLightSwitch::CreateRoomLights()
{
	UStaticMesh* CubeMesh = Plate->GetStaticMesh();
	PanelMaterial = AtlantaSurfaces::CreateMaterial(AtlantaSurfaces::LoadBaseMaterial(), this, EAtlantaSurface::LightPanel);

	for (const FAtlantaRoomLight& RoomLight : RoomLights)
	{
		UStaticMeshComponent* Panel = NewObject<UStaticMeshComponent>(this);
		Panel->SetupAttachment(RootComponent);
		Panel->SetStaticMesh(CubeMesh);
		Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Panel->SetCanEverAffectNavigation(false);
		Panel->SetCastShadow(false);
		Panel->SetMaterial(0, PanelMaterial);
		Panel->RegisterComponent();
		Panel->SetWorldLocationAndRotation(FVector(RoomLight.Location) + FVector(0.0, 0.0, 1.0), FQuat::Identity);
		Panel->SetWorldScale3D(FVector(RoomLight.PanelSize.X, RoomLight.PanelSize.Y, 2.0) / 100.0);

		// Movable and shadowless: no baked lighting in this project, and interiors stay cheap.
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Lumens);
		Lamp->SetIntensity(RoomLight.Lumens);
		Lamp->SetLightColor(RoomLightColor);
		Lamp->SetAttenuationRadius(RoomLight.AttenuationRadius);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		Lamp->SetWorldLocation(FVector(RoomLight.Location) - FVector(0.0, 0.0, 28.0));
		Lights.Add(Lamp);
	}
}

void AAtlantaLightSwitch::HandleInteracted(UAtlantaInteractableComponent* InteractedComponent, APawn* InstigatorPawn)
{
	bLightsOn = !bLightsOn;
	// RepNotifies do not run on the server by themselves.
	OnRep_LightsOn();
}

void AAtlantaLightSwitch::OnRep_LightsOn()
{
	ApplyLightState();
}

void AAtlantaLightSwitch::ApplyLightState()
{
	InteractPoint->SetPromptText(bLightsOn ? LOCTEXT("LightsOff", "Turn lights off") : LOCTEXT("LightsOn", "Turn lights on"));
	Rocker->SetRelativeLocation(FVector(1.6, 0.0, bLightsOn ? RockerTravel : -RockerTravel));

	for (UPointLightComponent* Lamp : Lights)
	{
		if (Lamp)
		{
			Lamp->SetVisibility(bLightsOn);
		}
	}
	// Off: the panel shows the plain ceiling paint instead of glowing.
	AtlantaSurfaces::ApplyLamp(PanelMaterial, EAtlantaSurface::LightPanel, EAtlantaSurface::StoreWall, bLightsOn);
}

#undef LOCTEXT_NAMESPACE

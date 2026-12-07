#include "AtlantaDoor.h"

#include "AtlantaInteractableComponent.h"
#include "AtlantaSurfaces.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AtlantaDoor"

AAtlantaDoor::AAtlantaDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(false);
	// Doors are seen from across the street; the default 150 m relevancy would make them pop in.
	SetNetCullDistanceSquared(FMath::Square(40000.f));

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	const double CubeSize = 100.0;

	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Hinge);
	Panel->SetStaticMesh(CubeFinder.Object);
	Panel->SetRelativeLocation(FVector(0.0, DoorWidth * 0.5, DoorHeight * 0.5));
	Panel->SetRelativeScale3D(FVector(DoorThickness, DoorWidth, DoorHeight) / CubeSize);
	Panel->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Panel->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Panel->SetCanEverAffectNavigation(false);

	GlassInset = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassInset"));
	GlassInset->SetupAttachment(Hinge);
	GlassInset->SetStaticMesh(CubeFinder.Object);
	GlassInset->SetRelativeLocation(FVector(0.0, DoorWidth * 0.5, DoorHeight * 0.5 + 10.0));
	GlassInset->SetRelativeScale3D(FVector(DoorThickness + 1.0, DoorWidth - 20.0, DoorHeight - 60.0) / CubeSize);
	GlassInset->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlassInset->SetCanEverAffectNavigation(false);

	PushBar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PushBar"));
	PushBar->SetupAttachment(Hinge);
	PushBar->SetStaticMesh(CubeFinder.Object);
	PushBar->SetRelativeLocation(FVector(0.0, DoorWidth * 0.55, 105.0));
	PushBar->SetRelativeScale3D(FVector(DoorThickness + 8.0, DoorWidth * 0.6, 4.0) / CubeSize);
	PushBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PushBar->SetCanEverAffectNavigation(false);

	// The interaction point rides on the hinge, so the prompt follows the handle as the door swings.
	InteractPoint = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("InteractPoint"));
	InteractPoint->SetupAttachment(Hinge);
	InteractPoint->SetRelativeLocation(FVector(0.0, DoorWidth * 0.8, 105.0));
	InteractPoint->SetPromptText(LOCTEXT("OpenDoor", "Open door"));
}

void AAtlantaDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAtlantaDoor, OpenState);
	DOREPLIFETIME_CONDITION(AAtlantaDoor, Style, COND_InitialOnly);
}

void AAtlantaDoor::BeginPlay()
{
	Super::BeginPlay();

	ApplyStyle();

	// Late joiners see the door where it already is instead of watching it swing.
	CurrentYaw = GetTargetYaw();
	Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
	OnRep_OpenState();

	if (HasAuthority())
	{
		InteractPoint->OnInteracted.AddDynamic(this, &AAtlantaDoor::HandleInteracted);
	}
}

void AAtlantaDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float TargetYaw = GetTargetYaw();
	CurrentYaw = FMath::FInterpTo(CurrentYaw, TargetYaw, DeltaSeconds, SwingSpeed);
	if (FMath::IsNearlyEqual(CurrentYaw, TargetYaw, 0.1f))
	{
		CurrentYaw = TargetYaw;
		SetActorTickEnabled(false);
	}

	Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
}

void AAtlantaDoor::HandleInteracted(UAtlantaInteractableComponent* InteractedComponent, APawn* InstigatorPawn)
{
	if (OpenState != 0)
	{
		SetOpenState(0);
		return;
	}

	// Swing away from the player: positive yaw moves the free edge towards local -X.
	int8 Direction = 1;
	if (InstigatorPawn)
	{
		const FVector LocalPosition = GetActorTransform().InverseTransformPosition(InstigatorPawn->GetActorLocation());
		Direction = static_cast<int8>(LocalPosition.X >= 0.0 ? 1 : -1);
	}
	SetOpenState(Direction);
}

void AAtlantaDoor::SetOpenState(int8 NewState)
{
	if (!HasAuthority() || OpenState == NewState)
	{
		return;
	}

	OpenState = NewState;
	// RepNotifies do not run on the server by themselves.
	OnRep_OpenState();

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(AutoCloseTimer);
	if (OpenState != 0)
	{
		Timers.SetTimer(AutoCloseTimer, this, &AAtlantaDoor::TryAutoClose, AutoCloseDelay, false);
	}
}

void AAtlantaDoor::TryAutoClose()
{
	// Doorway center in the closed position; a sphere the size of the door covers the swing.
	const FVector DoorwayCenter = GetActorTransform().TransformPosition(FVector(0.0, DoorWidth * 0.5, 100.0));
	const bool bDoorwayOccupied = GetWorld()->OverlapAnyTestByObjectType(DoorwayCenter, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(DoorWidth));

	if (bDoorwayOccupied)
	{
		GetWorldTimerManager().SetTimer(AutoCloseTimer, this, &AAtlantaDoor::TryAutoClose, 1.f, false);
		return;
	}

	SetOpenState(0);
}

void AAtlantaDoor::OnRep_OpenState()
{
	InteractPoint->SetPromptText(OpenState != 0 ? LOCTEXT("CloseDoor", "Close door") : LOCTEXT("OpenDoor", "Open door"));
	SetActorTickEnabled(true);
}

void AAtlantaDoor::OnRep_Style()
{
	ApplyStyle();
}

void AAtlantaDoor::ApplyStyle()
{
	const bool bGlass = Style == EAtlantaDoorStyle::Glass;
	GlassInset->SetVisibility(bGlass);

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UMaterialInterface* BaseMaterial = AtlantaSurfaces::LoadBaseMaterial();
	Panel->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, bGlass ? EAtlantaSurface::Aluminum : EAtlantaSurface::MetalDark));
	GlassInset->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::GlassDark));
	PushBar->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::MetalLight));
}

#undef LOCTEXT_NAMESPACE

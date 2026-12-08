#include "AtlantaPedestrian.h"

#include "AIController.h"
#include "AtlantaAmbientMaterials.h"
#include "AtlantaCityLayout.h"
#include "AtlantaCitySubsystem.h"
#include "AtlantaWorldClock.h"
#include "Character/AtlantaCharacterAppearance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * The walking line runs this far inside the curb: clear of the lamps, trees and bins that stand
	 * 90 cm from the curb, and of the shop fronts at the lot edge 500 cm in.
	 */
	constexpr float WalkRingInset = 350.f;
	/** Where pedestrians wait to cross: on the sidewalk, just behind the curb. */
	constexpr float WalkCurbInset = 100.f;
	constexpr float WalkArriveRadius = 60.f;
	constexpr float WalkCrossChance = 0.35f;
	/** Green a pedestrian needs before stepping off the curb: a 14 m street at about 1.4 m/s, plus margin. */
	constexpr float WalkMinGreenLeft = 12.f;
	/** Without 40 cm of progress in this time the pedestrian is stuck and turns around. */
	constexpr float WalkStuckSeconds = 5.f;
	constexpr float WalkMinProgress = 40.f;
	constexpr float WalkCapsuleRadius = 34.f;
	constexpr float WalkCapsuleHalfHeight = 90.f;

	const EAtlantaSurface WalkTopColors[] = {
		EAtlantaSurface::ClothNavy,
		EAtlantaSurface::ClothOlive,
		EAtlantaSurface::ClothRust,
		EAtlantaSurface::ClothCharcoal,
		EAtlantaSurface::ClothDenim,
		EAtlantaSurface::ClothCream,
	};
	const EAtlantaSurface WalkBottomColors[] = {
		EAtlantaSurface::ClothDenim,
		EAtlantaSurface::ClothCharcoal,
		EAtlantaSurface::ClothNavy,
	};

	/** Corners in clockwise order NE, SE, SW, NW, as signs of (north, east). */
	FVector2D WalkCornerSigns(int32 InCorner)
	{
		switch (InCorner & 3)
		{
		case 0:
			return FVector2D(1.0, 1.0);
		case 1:
			return FVector2D(-1.0, 1.0);
		case 2:
			return FVector2D(-1.0, -1.0);
		default:
			return FVector2D(1.0, -1.0);
		}
	}

	int32 WalkCornerFromSigns(double NorthSign, double EastSign)
	{
		if (NorthSign > 0.0)
		{
			return EastSign > 0.0 ? 0 : 3;
		}
		return EastSign > 0.0 ? 1 : 2;
	}

	FVector2D WalkCornerPoint(const FAtlantaCityLayout& InLayout, int32 InRow, int32 InCol, int32 InCorner)
	{
		const double Ring = InLayout.PlatformSize * 0.5 - WalkRingInset;
		return InLayout.GetBlockCenter(InRow, InCol) + WalkCornerSigns(InCorner) * Ring;
	}

	/** Distance from a block's centre to the centre line of the crosswalks beside it. */
	double WalkCrosswalkOffset(const FAtlantaCityLayout& InLayout)
	{
		return InLayout.GetPitch() * 0.5 - InLayout.GetCrosswalkDistance();
	}

	/** One part of the primitive body: an engine basic shape (100 cm), no collision. */
	void WalkSetupBodyPart(UStaticMeshComponent* Part, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& PartLocation, const FVector& Size)
	{
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(PartLocation);
		Part->SetRelativeScale3D(Size / 100.0);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	}
}

AAtlantaPedestrian::AAtlantaPedestrian(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(WalkCapsuleRadius, WalkCapsuleHalfHeight);
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// A plain AI controller possesses it on the server; the walking logic lives in this class.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	SetNetUpdateFrequency(20.f);
	SetNetCullDistanceSquared(FMath::Square(20000.f));

	UCharacterMovementComponent* WalkMovement = GetCharacterMovement();
	WalkMovement->bOrientRotationToMovement = true;
	WalkMovement->RotationRate = FRotator(0.f, 300.f, 0.f);
	WalkMovement->MaxWalkSpeed = 145.f;
	WalkMovement->MaxAcceleration = 600.f;
	WalkMovement->BrakingDecelerationWalking = 600.f;
	// RVO: pedestrians steer around each other (and around players) instead of pushing.
	WalkMovement->bUseRVOAvoidance = true;
	WalkMovement->AvoidanceConsiderationRadius = 300.f;
	WalkMovement->AvoidanceWeight = 0.5f;

	// Mannequin placement as for the player: feet on the capsule bottom, facing +X. Animation only
	// runs where the pedestrian is drawn, so a dedicated server never ticks the anim graph.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -WalkCapsuleHalfHeight), FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> WalkCylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WalkSphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	FallbackBody = CreateDefaultSubobject<USceneComponent>(TEXT("FallbackBody"));
	FallbackBody->SetupAttachment(GetCapsuleComponent());
	FallbackBody->SetRelativeLocation(FVector(0.0, 0.0, -WalkCapsuleHalfHeight));

	FallbackLegs = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackLegs"));
	WalkSetupBodyPart(FallbackLegs, FallbackBody, WalkCylinderFinder.Object, FVector(0.0, 0.0, 42.0), FVector(40.0, 40.0, 84.0));

	FallbackTorso = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackTorso"));
	WalkSetupBodyPart(FallbackTorso, FallbackBody, WalkCylinderFinder.Object, FVector(0.0, 0.0, 113.0), FVector(50.0, 50.0, 62.0));

	FallbackHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackHead"));
	WalkSetupBodyPart(FallbackHead, FallbackBody, WalkSphereFinder.Object, FVector(0.0, 0.0, 159.0), FVector(28.0, 28.0, 28.0));
}

void AAtlantaPedestrian::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AAtlantaPedestrian, Look, COND_InitialOnly);
}

void AAtlantaPedestrian::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	if (AtlantaCharacterAppearance::TryApplyMannequin(GetMesh()))
	{
		FallbackBody->SetVisibility(false, true);
	}
	else
	{
		bUsingFallbackBody = true;
	}
}

void AAtlantaPedestrian::BeginPlay()
{
	Super::BeginPlay();

	// Only the server decides where pedestrians go; clients get the movement replicated.
	SetActorTickEnabled(HasAuthority());
	ApplyLook();
}

void AAtlantaPedestrian::OnRep_Look()
{
	ApplyLook();
}

void AAtlantaPedestrian::ApplyLook()
{
	if (!bUsingFallbackBody || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	constexpr int32 TopCount = static_cast<int32>(UE_ARRAY_COUNT(WalkTopColors));
	constexpr int32 BottomCount = static_cast<int32>(UE_ARRAY_COUNT(WalkBottomColors));
	FallbackTorso->SetMaterial(0, AtlantaAmbientMaterials::FindSurfaceMaterial(this, WalkTopColors[Look % TopCount]));
	FallbackLegs->SetMaterial(0, AtlantaAmbientMaterials::FindSurfaceMaterial(this, WalkBottomColors[(Look / TopCount) % BottomCount]));
	FallbackHead->SetMaterial(0, AtlantaAmbientMaterials::FindSurfaceMaterial(this, EAtlantaSurface::BodyBone));
}

FVector AAtlantaPedestrian::InitWalk(const FAtlantaCityLayout& InLayout, int32 InRow, int32 InCol, int32 Side, float Fraction,
	bool bInClockwise, int32 WalkSeed, uint8 InLook)
{
	BlockRow = InRow;
	BlockCol = InCol;
	bClockwise = bInClockwise;
	Look = static_cast<uint8>(InLook % LookCount);
	WalkRng.Initialize(WalkSeed);
	GetCharacterMovement()->MaxWalkSpeed = WalkRng.FRandRange(125.f, 165.f);

	// Side s of the ring runs clockwise from corner s - 1 to corner s (north side: NW to NE).
	const int32 SideIndex = Side & 3;
	const int32 FromCorner = (SideIndex + 3) & 3;
	const FVector2D Start = FMath::Lerp(WalkCornerPoint(InLayout, InRow, InCol, FromCorner),
		WalkCornerPoint(InLayout, InRow, InCol, SideIndex), static_cast<double>(FMath::Clamp(Fraction, 0.f, 1.f)));

	Phase = EAtlantaWalkPhase::Sidewalk;
	Corner = bClockwise ? SideIndex : FromCorner;
	SetWaypoint(WalkCornerPoint(InLayout, BlockRow, BlockCol, Corner));

	return FVector(Start, InLayout.CurbHeight + WalkCapsuleHalfHeight + 2.f);
}

void AAtlantaPedestrian::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		SimulateServer(DeltaSeconds);
	}
}

void AAtlantaPedestrian::SetWaypoint(const FVector2D& NewWaypoint)
{
	Waypoint = NewWaypoint;
	BestDistance = TNumericLimits<float>::Max();
	StuckSeconds = 0.f;
}

void AAtlantaPedestrian::SimulateServer(float DeltaSeconds)
{
	const UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this);
	if (!CitySubsystem || !CitySubsystem->IsCityBuilt())
	{
		return;
	}
	const FAtlantaCityLayout& CityLayout = CitySubsystem->GetLayout();

	const FVector Here = GetActorLocation();
	if (Here.Z < -2000.0)
	{
		// Fell out of the world (should not happen on the generated ground); do not simulate it forever.
		Destroy();
		return;
	}

	if (Phase == EAtlantaWalkPhase::WaitForSignal)
	{
		const FAtlantaSignalState Signal = AtlantaSignals::Evaluate(AAtlantaWorldClock::GetServerTime(GetWorld()));
		// Walking along X crosses an east-west street, which is safe while north-south traffic has green.
		if (Signal.IsGreen(bCrossAlongX) && Signal.TimeLeft >= WalkMinGreenLeft)
		{
			Phase = EAtlantaWalkPhase::Crossing;
			SetWaypoint(FarCurb);
		}
		return;
	}

	const FVector2D ToWaypoint = Waypoint - FVector2D(Here);
	const float Distance = static_cast<float>(ToWaypoint.Size());
	if (Distance <= WalkArriveRadius)
	{
		ArriveAtWaypoint(CityLayout);
		return;
	}

	AddMovementInput(FVector(ToWaypoint / Distance, 0.0), 1.f);

	if (Distance < BestDistance - WalkMinProgress)
	{
		BestDistance = Distance;
		StuckSeconds = 0.f;
	}
	else
	{
		StuckSeconds += DeltaSeconds;
		if (StuckSeconds > WalkStuckSeconds)
		{
			RecoverFromStuck(CityLayout);
		}
	}
}

void AAtlantaPedestrian::ArriveAtWaypoint(const FAtlantaCityLayout& InLayout)
{
	switch (Phase)
	{
	case EAtlantaWalkPhase::Sidewalk:
		if (!bJustCrossed && WalkRng.FRand() < WalkCrossChance && PlanCrossing(InLayout))
		{
			Phase = EAtlantaWalkPhase::ToCurb;
			return;
		}
		bJustCrossed = false;
		Corner = bClockwise ? (Corner + 1) & 3 : (Corner + 3) & 3;
		SetWaypoint(WalkCornerPoint(InLayout, BlockRow, BlockCol, Corner));
		return;

	case EAtlantaWalkPhase::ToCurb:
		Phase = EAtlantaWalkPhase::WaitForSignal;
		return;

	case EAtlantaWalkPhase::Crossing:
		Phase = EAtlantaWalkPhase::Rejoin;
		BlockRow = CrossRow;
		BlockCol = CrossCol;
		SetWaypoint(WalkCornerPoint(InLayout, BlockRow, BlockCol, RejoinCorner));
		return;

	case EAtlantaWalkPhase::Rejoin:
		// Back on a ring: carry on to the next corner of the new block.
		Phase = EAtlantaWalkPhase::Sidewalk;
		Corner = bClockwise ? (RejoinCorner + 1) & 3 : (RejoinCorner + 3) & 3;
		SetWaypoint(WalkCornerPoint(InLayout, BlockRow, BlockCol, Corner));
		return;

	case EAtlantaWalkPhase::WaitForSignal:
		return;
	}
}

bool AAtlantaPedestrian::PlanCrossing(const FAtlantaCityLayout& InLayout)
{
	const FVector2D Signs = WalkCornerSigns(Corner);
	// The block across the east-west street (north is row - 1) and across the north-south street.
	const int32 RowAcross = BlockRow - (Signs.X > 0.0 ? 1 : -1);
	const int32 ColAcross = BlockCol + (Signs.Y > 0.0 ? 1 : -1);
	const bool bCanCrossX = RowAcross >= 0 && RowAcross < InLayout.Rows;
	const bool bCanCrossY = ColAcross >= 0 && ColAcross < InLayout.Cols;
	if (!bCanCrossX && !bCanCrossY)
	{
		return false;
	}
	bCrossAlongX = bCanCrossX && (!bCanCrossY || WalkRng.FRand() < 0.5f);

	const FVector2D BlockCenter = InLayout.GetBlockCenter(BlockRow, BlockCol);
	const double CurbDistance = InLayout.PlatformSize * 0.5 - WalkCurbInset;
	const double FarCurbDistance = InLayout.GetPitch() - CurbDistance;
	const double CrosswalkDistance = WalkCrosswalkOffset(InLayout);

	if (bCrossAlongX)
	{
		CrossRow = RowAcross;
		CrossCol = BlockCol;
		SetWaypoint(BlockCenter + FVector2D(Signs.X * CurbDistance, Signs.Y * CrosswalkDistance));
		FarCurb = BlockCenter + FVector2D(Signs.X * FarCurbDistance, Signs.Y * CrosswalkDistance);
		RejoinCorner = WalkCornerFromSigns(-Signs.X, Signs.Y);
	}
	else
	{
		CrossRow = BlockRow;
		CrossCol = ColAcross;
		SetWaypoint(BlockCenter + FVector2D(Signs.X * CrosswalkDistance, Signs.Y * CurbDistance));
		FarCurb = BlockCenter + FVector2D(Signs.X * CrosswalkDistance, Signs.Y * FarCurbDistance);
		RejoinCorner = WalkCornerFromSigns(Signs.X, -Signs.Y);
	}
	return true;
}

void AAtlantaPedestrian::RecoverFromStuck(const FAtlantaCityLayout& InLayout)
{
	switch (Phase)
	{
	case EAtlantaWalkPhase::Crossing:
	{
		// Never turn back in the road. Cars stop for pedestrians, so whatever blocks the way is
		// usually another person: step a little to the side and keep going.
		const FVector2D Across = (FarCurb - FVector2D(GetActorLocation())).GetSafeNormal();
		SetWaypoint(FarCurb + FVector2D(-Across.Y, Across.X) * static_cast<double>(WalkRng.FRandRange(-150.f, 150.f)));
		return;
	}

	case EAtlantaWalkPhase::Sidewalk:
		// Turn around towards the corner it came from.
		Corner = bClockwise ? (Corner + 3) & 3 : (Corner + 1) & 3;
		bClockwise = !bClockwise;
		break;

	case EAtlantaWalkPhase::ToCurb:
		// Back to the corner it left; it walks on instead of crossing.
		break;

	case EAtlantaWalkPhase::Rejoin:
		Corner = bClockwise ? (RejoinCorner + 1) & 3 : (RejoinCorner + 3) & 3;
		break;

	case EAtlantaWalkPhase::WaitForSignal:
		return;
	}

	Phase = EAtlantaWalkPhase::Sidewalk;
	bJustCrossed = true;
	SetWaypoint(WalkCornerPoint(InLayout, BlockRow, BlockCol, Corner));
}

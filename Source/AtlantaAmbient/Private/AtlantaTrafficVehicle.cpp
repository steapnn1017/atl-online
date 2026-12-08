#include "AtlantaTrafficVehicle.h"

#include "AtlantaAmbientMaterials.h"
#include "AtlantaCityLayout.h"
#include "AtlantaCitySubsystem.h"
#include "AtlantaWorldClock.h"
#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Collision box half extents (cm). The actor's origin is the box centre, TrafficHalfHeight above the road. */
	constexpr float TrafficHalfLength = 240.f;
	constexpr float TrafficHalfWidth = 96.f;
	constexpr float TrafficHalfHeight = 80.f;

	/** Driving dynamics, cm/s and cm/s^2. */
	constexpr float TrafficAcceleration = 280.f;
	constexpr float TrafficComfortBrake = 550.f;
	constexpr float TrafficHardBrake = 1600.f;
	constexpr float TrafficTurnSpeed = 650.f;

	/** Free space kept to whatever is in front, bumper to bumper. */
	constexpr float TrafficSafeGap = 250.f;
	/**
	 * Right turns hug the corner: from the curb lane a wider bend would cross the sidewalk, since
	 * the lane centre is only 175 cm from the curb. Left turns (edge streets only) swing wider.
	 */
	constexpr float TrafficRightTurnRadius = 350.f;
	constexpr float TrafficLeftTurnRadius = 700.f;
	/** Cars stop this far behind the stop line, measured to the front bumper. */
	constexpr float TrafficStopLineMargin = 20.f;

	constexpr float TrafficScanInterval = 0.1f;
	constexpr float TrafficScanHalfWidth = 110.f;
	/** A car held up this long by another car while its light is green ignores cars for a moment. */
	constexpr float TrafficStandoffSeconds = 8.f;
	constexpr float TrafficIgnoreSeconds = 2.5f;
	constexpr float TrafficNoLimit = 1.0e6f;

	const EAtlantaSurface TrafficPaints[] = {
		EAtlantaSurface::CarPaintRed,
		EAtlantaSurface::CarPaintBlue,
		EAtlantaSurface::CarPaintSilver,
		EAtlantaSurface::CarPaintBlack,
		EAtlantaSurface::CarPaintWhite,
		EAtlantaSurface::CarPaintGreen,
		EAtlantaSurface::CarPaintCab,
	};

	FVector2D TrafficHeadingVector(int32 InHeading)
	{
		switch (InHeading & 3)
		{
		case 0:
			return FVector2D(1.0, 0.0);
		case 1:
			return FVector2D(0.0, 1.0);
		case 2:
			return FVector2D(-1.0, 0.0);
		default:
			return FVector2D(0.0, -1.0);
		}
	}

	/** Step to the next intersection, as (north-south street index, east-west street index). Row 0 is the north edge. */
	FIntPoint TrafficHeadingStep(int32 InHeading)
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

	bool TrafficIsValidIntersection(const FAtlantaCityLayout& InLayout, const FIntPoint& Intersection)
	{
		return Intersection.X >= 0 && Intersection.X <= InLayout.Cols && Intersection.Y >= 0 && Intersection.Y <= InLayout.Rows;
	}

	/** Highest speed from which the car still stops comfortably within Distance. */
	float TrafficStoppingSpeed(float Distance)
	{
		return FMath::Sqrt(2.f * TrafficComfortBrake * FMath::Max(Distance, 0.f));
	}

	FTransform TrafficPathTransform(const FAtlantaTrafficCurve& Curve, float T)
	{
		const FVector2D Point = Curve.Evaluate(T);
		const FVector2D Tangent = Curve.Derivative(T);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Tangent.Y), static_cast<float>(Tangent.X)));
		return FTransform(FRotator(0.f, Yaw, 0.f), FVector(Point, TrafficHalfHeight));
	}

	/** One body part from an engine basic shape (100 cm, pivot at its centre). Center is measured from the road. */
	void TrafficAddPart(AActor* Car, UStaticMesh* Mesh, EAtlantaSurface Surface, const FVector& Center, const FVector& Size,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (!Mesh)
		{
			return;
		}

		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Car);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(AtlantaSurfaces::GetLook(Surface).bCastShadow);
		Part->SetMaterial(0, AtlantaAmbientMaterials::FindSurfaceMaterial(Car, Surface));
		Part->SetupAttachment(Car->GetRootComponent());
		Part->SetRelativeLocationAndRotation(Center - FVector(0.0, 0.0, TrafficHalfHeight), Rotation);
		Part->SetRelativeScale3D(Size / 100.0);
		Part->RegisterComponent();
		Car->AddInstanceComponent(Part);
	}
}

FAtlantaTrafficCurve FAtlantaTrafficCurve::MakeLine(const FVector2D& From, const FVector2D& To)
{
	FAtlantaTrafficCurve Curve;
	Curve.P0 = From;
	Curve.P1 = (From + To) * 0.5;
	Curve.P2 = To;
	return Curve;
}

FAtlantaTrafficCurve FAtlantaTrafficCurve::MakeBend(const FVector2D& From, const FVector2D& Corner, const FVector2D& To)
{
	FAtlantaTrafficCurve Curve;
	Curve.P0 = From;
	Curve.P1 = Corner;
	Curve.P2 = To;
	Curve.bCurved = true;
	return Curve;
}

FVector2D FAtlantaTrafficCurve::Evaluate(float T) const
{
	const double U = 1.0 - T;
	return P0 * (U * U) + P1 * (2.0 * U * T) + P2 * (static_cast<double>(T) * T);
}

FVector2D FAtlantaTrafficCurve::Derivative(float T) const
{
	return (P1 - P0) * (2.0 * (1.0 - T)) + (P2 - P1) * (2.0 * T);
}

AAtlantaTrafficVehicle::AAtlantaTrafficVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(10.f);
	SetNetCullDistanceSquared(FMath::Square(30000.f));

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->InitBoxExtent(FVector(TrafficHalfLength, TrafficHalfWidth, TrafficHalfHeight));
	Collision->SetMobility(EComponentMobility::Movable);
	Collision->SetCollisionObjectType(ECC_Vehicle);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	// Like thin city props: the third-person camera passes through instead of snapping in front of the car.
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(false);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> TrafficCubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TrafficCylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	CubeMesh = TrafficCubeFinder.Object;
	CylinderMesh = TrafficCylinderFinder.Object;
}

void AAtlantaTrafficVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AAtlantaTrafficVehicle, Style, COND_InitialOnly);
	DOREPLIFETIME(AAtlantaTrafficVehicle, NetState);
}

FTransform AAtlantaTrafficVehicle::InitRoute(const FAtlantaCityLayout& InLayout, const FIntPoint& From, int32 InHeading, int32 InLane,
	float Fraction, int32 RouteSeed, uint8 InStyle, float InCruiseSpeed)
{
	Heading = InHeading & 3;
	Lane = FMath::Clamp(InLane, 0, 1);
	Style = static_cast<uint8>(InStyle % StyleCount);
	CruiseSpeed = FMath::Max(InCruiseSpeed, TrafficTurnSpeed);
	RouteRng.Initialize(RouteSeed);

	Target = From;
	StartSegment(InLayout);
	PieceT = FMath::Clamp(Fraction, 0.f, 0.95f);
	Speed = CruiseSpeed * 0.5f;

	return TrafficPathTransform(Pieces[PieceIndex], PieceT);
}

void AAtlantaTrafficVehicle::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() != NM_DedicatedServer)
	{
		BuildBody();
	}

	if (HasAuthority() && !Pieces.IsEmpty())
	{
		PlaceOnPath();
	}
}

void AAtlantaTrafficVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		SimulateServer(DeltaSeconds);
	}
	else
	{
		FollowNetState(DeltaSeconds);
	}
}

FVector2D AAtlantaTrafficVehicle::GetIntersectionLocation(const FAtlantaCityLayout& InLayout, const FIntPoint& Intersection) const
{
	return FVector2D(InLayout.GetEastWestStreetX(Intersection.Y), InLayout.GetNorthSouthStreetY(Intersection.X));
}

float AAtlantaTrafficVehicle::GetWaitDistance(const FAtlantaCityLayout& InLayout) const
{
	// The path is traced by the car's centre, so it ends half a car before the stop line.
	return InLayout.GetStopLineDistance() + TrafficStopLineMargin + TrafficHalfLength;
}

void AAtlantaTrafficVehicle::StartSegment(const FAtlantaCityLayout& InLayout)
{
	const FIntPoint From = Target;
	Target = From + TrafficHeadingStep(Heading);

	const FVector2D Direction = TrafficHeadingVector(Heading);
	const FVector2D RightSide = TrafficHeadingVector(Heading + 1);
	const FVector2D LaneShift = RightSide * InLayout.GetLaneOffset(Lane);
	const float WaitDistance = GetWaitDistance(InLayout);

	Pieces.Reset();
	Pieces.Add(FAtlantaTrafficCurve::MakeLine(
		GetIntersectionLocation(InLayout, From) + Direction * WaitDistance + LaneShift,
		GetIntersectionLocation(InLayout, Target) - Direction * WaitDistance + LaneShift));
	PieceIndex = 0;
	PieceT = 0.f;
	bTurning = false;
	bCommittedToSignal = false;

	ChooseNextHeading(InLayout);
}

void AAtlantaTrafficVehicle::ChooseNextHeading(const FAtlantaCityLayout& InLayout)
{
	const int32 RightHeading = (Heading + 1) & 3;
	const int32 LeftHeading = (Heading + 3) & 3;
	const bool bCanStraight = TrafficIsValidIntersection(InLayout, Target + TrafficHeadingStep(Heading));
	const bool bCanRight = TrafficIsValidIntersection(InLayout, Target + TrafficHeadingStep(RightHeading));
	const bool bCanLeft = TrafficIsValidIntersection(InLayout, Target + TrafficHeadingStep(LeftHeading));
	const bool bCurbLane = Lane == 1;

	// The curb lane turns right, the inner lane turns left, so turning paths never cross. Each
	// lane may still take the only way out of a corner.
	int32 Choices[3] = { 0, 0, 0 };
	float ChoiceWeights[3] = { 0.f, 0.f, 0.f };
	int32 ChoiceCount = 0;
	if (bCanStraight)
	{
		Choices[ChoiceCount] = Heading;
		ChoiceWeights[ChoiceCount++] = 3.f;
	}
	if (bCanRight && (bCurbLane || (!bCanStraight && !bCanLeft)))
	{
		Choices[ChoiceCount] = RightHeading;
		ChoiceWeights[ChoiceCount++] = 2.f;
	}
	if (bCanLeft && !bCanStraight && (!bCurbLane || !bCanRight))
	{
		Choices[ChoiceCount] = LeftHeading;
		ChoiceWeights[ChoiceCount++] = 2.f;
	}

	if (ChoiceCount == 0)
	{
		// Unreachable on a full grid (every intersection has at least two streets); keep moving anyway.
		NextHeading = bCanRight ? RightHeading : LeftHeading;
		return;
	}

	float TotalWeight = 0.f;
	for (int32 Index = 0; Index < ChoiceCount; ++Index)
	{
		TotalWeight += ChoiceWeights[Index];
	}
	float Pick = RouteRng.FRand() * TotalWeight;
	NextHeading = Choices[ChoiceCount - 1];
	for (int32 Index = 0; Index < ChoiceCount; ++Index)
	{
		Pick -= ChoiceWeights[Index];
		if (Pick <= 0.f)
		{
			NextHeading = Choices[Index];
			break;
		}
	}
}

void AAtlantaTrafficVehicle::StartTurn(const FAtlantaCityLayout& InLayout)
{
	const FVector2D Center = GetIntersectionLocation(InLayout, Target);
	const FVector2D Direction = TrafficHeadingVector(Heading);
	const FVector2D RightSide = TrafficHeadingVector(Heading + 1);
	const FVector2D NewDirection = TrafficHeadingVector(NextHeading);
	const FVector2D NewRightSide = TrafficHeadingVector(NextHeading + 1);
	const float LaneOffset = InLayout.GetLaneOffset(Lane);
	const float WaitDistance = GetWaitDistance(InLayout);

	const FVector2D Entry = Center - Direction * WaitDistance + RightSide * LaneOffset;
	const FVector2D Exit = Center + NewDirection * WaitDistance + NewRightSide * LaneOffset;

	Pieces.Reset();
	if (NextHeading == Heading)
	{
		Pieces.Add(FAtlantaTrafficCurve::MakeLine(Entry, Exit));
	}
	else
	{
		// Where the entry lane and the exit lane cross; the bend is cut around that corner.
		const FVector2D Corner = Center + RightSide * LaneOffset + NewRightSide * LaneOffset;
		const float Radius = NextHeading == ((Heading + 1) & 3) ? TrafficRightTurnRadius : TrafficLeftTurnRadius;
		const FVector2D BendStart = Corner - Direction * Radius;
		const FVector2D BendEnd = Corner + NewDirection * Radius;
		Pieces.Add(FAtlantaTrafficCurve::MakeLine(Entry, BendStart));
		Pieces.Add(FAtlantaTrafficCurve::MakeBend(BendStart, Corner, BendEnd));
		Pieces.Add(FAtlantaTrafficCurve::MakeLine(BendEnd, Exit));
	}
	PieceIndex = 0;
	PieceT = 0.f;
	bTurning = true;
}

float AAtlantaTrafficVehicle::ScanAhead()
{
	bBlockedByVehicle = false;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return TrafficNoLimit;
	}

	const FVector Forward = GetActorForwardVector();
	const FVector Front = GetActorLocation() + Forward * TrafficHalfLength;
	const float LookAhead = FMath::Clamp(Speed * 1.6f + 600.f, 600.f, 2600.f);

	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_Pawn);
	ObjectTypes.AddObjectTypesToQuery(ECC_Vehicle);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AtlantaTrafficScan), false, this);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Front + Forward * (LookAhead * 0.5f), GetActorQuat(), ObjectTypes,
		FCollisionShape::MakeBox(FVector(LookAhead * 0.5f, TrafficScanHalfWidth, TrafficHalfHeight)), QueryParams);

	float NearestGap = TrafficNoLimit;
	bool bNearestIsVehicle = false;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AActor* Other = Overlap.GetActor();
		const UPrimitiveComponent* OtherComponent = Overlap.GetComponent();
		if (!Other || Other == this || !OtherComponent)
		{
			continue;
		}

		const bool bVehicle = OtherComponent->GetCollisionObjectType() == ECC_Vehicle;
		if (bVehicle && IgnoreVehiclesSeconds > 0.f)
		{
			continue;
		}

		// Distance from this car's front bumper to the near side of the obstacle.
		const float OtherDepth = bVehicle ? TrafficHalfLength : 40.f;
		const float Gap = static_cast<float>(FVector::DotProduct(Other->GetActorLocation() - Front, Forward)) - OtherDepth;
		if (Gap < NearestGap)
		{
			NearestGap = Gap;
			bNearestIsVehicle = bVehicle;
		}
	}

	if (NearestGap >= TrafficNoLimit)
	{
		return TrafficNoLimit;
	}
	bBlockedByVehicle = bNearestIsVehicle;
	return TrafficStoppingSpeed(NearestGap - TrafficSafeGap);
}

void AAtlantaTrafficVehicle::SimulateServer(float DeltaSeconds)
{
	const UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this);
	if (!CitySubsystem || !CitySubsystem->IsCityBuilt() || Pieces.IsEmpty())
	{
		return;
	}
	const FAtlantaCityLayout& CityLayout = CitySubsystem->GetLayout();

	IgnoreVehiclesSeconds = FMath::Max(0.f, IgnoreVehiclesSeconds - DeltaSeconds);
	ScanCooldown -= DeltaSeconds;
	if (ScanCooldown <= 0.f)
	{
		ScanCooldown = TrafficScanInterval;
		ObstacleSpeedLimit = ScanAhead();
	}

	float TargetSpeed = CruiseSpeed;
	bool bHoldAtLine = false;
	bShouldBeMoving = true;

	if (bTurning)
	{
		if (NextHeading != Heading)
		{
			TargetSpeed = FMath::Min(TargetSpeed, TrafficTurnSpeed);
		}
	}
	else
	{
		const float Remaining = (1.f - PieceT) * Pieces[0].StraightLength();
		if (NextHeading != Heading)
		{
			// Slow down in time for the bend.
			TargetSpeed = FMath::Min(TargetSpeed, FMath::Sqrt(FMath::Square(TrafficTurnSpeed) + 2.f * TrafficComfortBrake * Remaining));
		}

		if (!bCommittedToSignal)
		{
			const FAtlantaSignalState Signal = AtlantaSignals::Evaluate(AAtlantaWorldClock::GetServerTime(GetWorld()));
			const bool bNorthSouth = (Heading % 2) == 0;
			if (!Signal.IsGreen(bNorthSouth))
			{
				const float StoppingDistance = FMath::Square(Speed) / (2.f * TrafficComfortBrake);
				if (Signal.IsAmber(bNorthSouth) && Remaining < StoppingDistance)
				{
					// Too close to stop comfortably: clear the intersection (amber + all-red leave 5 s).
					bCommittedToSignal = true;
				}
				else
				{
					bHoldAtLine = true;
					bShouldBeMoving = false;
					TargetSpeed = FMath::Min(TargetSpeed, TrafficStoppingSpeed(Remaining));
				}
			}
		}
	}

	TargetSpeed = FMath::Min(TargetSpeed, ObstacleSpeedLimit);
	Speed = TargetSpeed > Speed
		? FMath::Min(TargetSpeed, Speed + TrafficAcceleration * DeltaSeconds)
		: FMath::Max(TargetSpeed, Speed - TrafficHardBrake * DeltaSeconds);

	// Two cars waiting on each other (possible only inside an intersection) would wait forever.
	if (bBlockedByVehicle && bShouldBeMoving && Speed < 10.f)
	{
		BlockedSeconds += DeltaSeconds;
		if (BlockedSeconds > TrafficStandoffSeconds)
		{
			BlockedSeconds = 0.f;
			IgnoreVehiclesSeconds = TrafficIgnoreSeconds;
			ScanCooldown = 0.f;
		}
	}
	else
	{
		BlockedSeconds = 0.f;
	}

	Advance(Speed * DeltaSeconds, bHoldAtLine, CityLayout);
	PlaceOnPath();

	NetState.Location = GetActorLocation();
	NetState.Yaw = FRotator::CompressAxisToShort(GetActorRotation().Yaw);
	NetState.Speed = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(Speed), 0, 65535));
}

void AAtlantaTrafficVehicle::Advance(float Distance, bool bHoldAtSegmentEnd, const FAtlantaCityLayout& InLayout)
{
	// A few steps at most: a frame never covers more than the rest of a piece plus a short one.
	for (int32 Step = 0; Step < 6 && Distance > KINDA_SMALL_NUMBER; ++Step)
	{
		const float Rate = static_cast<float>(Pieces[PieceIndex].Derivative(PieceT).Size());
		if (Rate > 1.f)
		{
			const float NewT = PieceT + Distance / Rate;
			if (NewT < 1.f)
			{
				PieceT = NewT;
				return;
			}
			Distance -= (1.f - PieceT) * Rate;
		}
		PieceT = 1.f;

		if (PieceIndex + 1 < Pieces.Num())
		{
			++PieceIndex;
			PieceT = 0.f;
			continue;
		}

		if (!bTurning)
		{
			if (bHoldAtSegmentEnd)
			{
				Speed = 0.f;
				return;
			}
			StartTurn(InLayout);
		}
		else
		{
			Heading = NextHeading;
			StartSegment(InLayout);
		}
	}
}

void AAtlantaTrafficVehicle::PlaceOnPath()
{
	SetActorTransform(TrafficPathTransform(Pieces[PieceIndex], PieceT));
}

void AAtlantaTrafficVehicle::OnRep_NetState()
{
	const UWorld* World = GetWorld();
	NetStateArrivalTime = World ? World->GetTimeSeconds() : 0.0;
	if (!bHasNetState)
	{
		bHasNetState = true;
		SetActorLocationAndRotation(FVector(NetState.Location), FRotator(0.f, FRotator::DecompressAxisFromShort(NetState.Yaw), 0.f));
	}
}

void AAtlantaTrafficVehicle::FollowNetState(float DeltaSeconds)
{
	const UWorld* World = GetWorld();
	if (!bHasNetState || !World)
	{
		return;
	}

	// Extrapolate the last update along the heading, then ease towards it so updates never pop.
	const double Age = FMath::Min(World->GetTimeSeconds() - NetStateArrivalTime, 0.3);
	const FRotator NetRotation(0.f, FRotator::DecompressAxisFromShort(NetState.Yaw), 0.f);
	const FVector Predicted = FVector(NetState.Location) + NetRotation.Vector() * (static_cast<double>(NetState.Speed) * Age);

	const FVector Current = GetActorLocation();
	const FVector NewLocation = FVector::DistSquared(Current, Predicted) > FMath::Square(800.0)
		? Predicted
		: FMath::Lerp(Current, Predicted, static_cast<double>(1.f - FMath::Exp(-10.f * DeltaSeconds)));
	SetActorLocationAndRotation(NewLocation, FMath::RInterpTo(GetActorRotation(), NetRotation, DeltaSeconds, 10.f));
}

void AAtlantaTrafficVehicle::BuildBody()
{
	using S = EAtlantaSurface;
	constexpr int32 PaintCount = static_cast<int32>(UE_ARRAY_COUNT(TrafficPaints));
	const EAtlantaSurface Paint = TrafficPaints[Style % PaintCount];
	const bool bVan = (Style / PaintCount) % 2 == 1;

	// Sizes in cm, heights measured from the road.
	const float BodyLength = bVan ? 470.f : 450.f;
	const float BodyWidth = bVan ? 190.f : 184.f;
	const float BodyTop = bVan ? 90.f : 76.f;
	const float CabinLength = bVan ? 330.f : 240.f;
	const float CabinWidth = bVan ? 176.f : 168.f;
	const float CabinX = bVan ? -10.f : -25.f;
	const float CabinTop = bVan ? 154.f : 128.f;
	const float WheelX = bVan ? 155.f : 145.f;
	const float WheelY = bVan ? 90.f : 86.f;
	constexpr float BodyBottom = 20.f;
	constexpr float WheelRadius = 34.f;
	const float HalfBody = BodyLength * 0.5f;

	TrafficAddPart(this, CubeMesh, Paint, FVector(0.f, 0.f, (BodyBottom + BodyTop) * 0.5f), FVector(BodyLength, BodyWidth, BodyTop - BodyBottom));
	TrafficAddPart(this, CubeMesh, S::CarGlass, FVector(CabinX, 0.f, (BodyTop + CabinTop) * 0.5f), FVector(CabinLength, CabinWidth, CabinTop - BodyTop));
	TrafficAddPart(this, CubeMesh, Paint, FVector(CabinX - 5.f, 0.f, CabinTop + 3.f), FVector(CabinLength - 26.f, CabinWidth - 6.f, 6.f));
	TrafficAddPart(this, CubeMesh, S::MetalDark, FVector(HalfBody + 2.f, 0.f, 32.f), FVector(8.f, BodyWidth, 16.f));
	TrafficAddPart(this, CubeMesh, S::MetalDark, FVector(-HalfBody - 2.f, 0.f, 32.f), FVector(8.f, BodyWidth, 16.f));

	const float Sides[] = { -1.f, 1.f };
	for (const float Side : Sides)
	{
		TrafficAddPart(this, CubeMesh, S::Headlight, FVector(HalfBody + 1.f, Side * (BodyWidth * 0.5f - 30.f), BodyTop - 14.f), FVector(6.f, 34.f, 14.f));
		TrafficAddPart(this, CubeMesh, S::Taillight, FVector(-HalfBody - 1.f, Side * (BodyWidth * 0.5f - 28.f), BodyTop - 12.f), FVector(6.f, 30.f, 12.f));
		for (const float End : Sides)
		{
			// Cylinder axis turned from Z to Y.
			TrafficAddPart(this, CylinderMesh, S::Tire, FVector(End * WheelX, Side * WheelY, WheelRadius),
				FVector(WheelRadius * 2.f, WheelRadius * 2.f, 24.f), FRotator(0.f, 0.f, 90.f));
		}
	}

	if (Paint == S::CarPaintCab)
	{
		// Taxi roof sign; lit at night like the street lamp heads.
		TrafficAddPart(this, CubeMesh, S::LampHead, FVector(CabinX - 10.f, 0.f, CabinTop + 15.f), FVector(40.f, 70.f, 18.f));
	}
}

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "AtlantaTrafficVehicle.generated.h"

class UBoxComponent;
class UStaticMesh;
struct FAtlantaCityLayout;

/** What a client needs to draw a car. Sent about ten times a second and extrapolated in between. */
USTRUCT()
struct ATLANTAAMBIENT_API FAtlantaVehicleNetState
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize10 Location = FVector::ZeroVector;

	/** Heading, FRotator::CompressAxisToShort. */
	UPROPERTY()
	uint16 Yaw = 0;

	/** Forward speed, cm/s. */
	UPROPERTY()
	uint16 Speed = 0;
};

/** One piece of a car's path: a quadratic curve on the ground plane (straight when P1 is the midpoint). */
struct FAtlantaTrafficCurve
{
	FVector2D P0 = FVector2D::ZeroVector;
	FVector2D P1 = FVector2D::ZeroVector;
	FVector2D P2 = FVector2D::ZeroVector;
	bool bCurved = false;

	static FAtlantaTrafficCurve MakeLine(const FVector2D& From, const FVector2D& To);
	static FAtlantaTrafficCurve MakeBend(const FVector2D& From, const FVector2D& Corner, const FVector2D& To);

	FVector2D Evaluate(float T) const;
	/** dP/dT; never zero for the curves built here. */
	FVector2D Derivative(float T) const;
	float StraightLength() const { return static_cast<float>(FVector2D::Distance(P0, P2)); }
};

/**
 * An ambient car driving the generated street grid.
 *
 * The server drives it kinematically along lanes: from intersection to intersection, waiting at
 * the stop line while the shared signal plan (AtlantaSignals) shows red, stopping on amber when it
 * can, and braking for anything in front of it (players, pedestrians, other cars). Clients receive
 * a compact state (position, heading, speed) and extrapolate and smooth between updates, so cars
 * move fluidly without replicating physics.
 *
 * Lane rules keep turning paths from crossing: the curb lane may go straight or turn right, the
 * lane next to the centre line goes straight, and a car turns left only where the street ends at
 * the district edge (so there is never oncoming traffic to cross).
 *
 * The body is built from engine primitives with the city's car surfaces. Its collision is a box of
 * object type Vehicle that blocks pawns, so players and pedestrians cannot walk through it.
 */
UCLASS(NotPlaceable, Transient)
class ATLANTAAMBIENT_API AAtlantaTrafficVehicle : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaTrafficVehicle();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Server, between SpawnActorDeferred and FinishSpawning: start in Lane (0 = by the centre line,
	 * 1 = by the curb) of the street that leaves intersection From in Heading (0 north, 1 east,
	 * 2 south, 3 west), Fraction of the way along it. Intersections are addressed as
	 * (north-south street index, east-west street index). Returns the transform to spawn at.
	 */
	FTransform InitRoute(const FAtlantaCityLayout& InLayout, const FIntPoint& From, int32 InHeading, int32 InLane,
		float Fraction, int32 RouteSeed, uint8 InStyle, float InCruiseSpeed);

	/** Number of body styles (paint and shape) InitRoute accepts. */
	static constexpr int32 StyleCount = 14;

private:
	// Server simulation.
	void SimulateServer(float DeltaSeconds);
	void StartSegment(const FAtlantaCityLayout& InLayout);
	void StartTurn(const FAtlantaCityLayout& InLayout);
	void ChooseNextHeading(const FAtlantaCityLayout& InLayout);
	/** Speed allowed by what is in front of the car; also tracks how long another car blocks it. */
	float ScanAhead();
	void Advance(float Distance, bool bHoldAtSegmentEnd, const FAtlantaCityLayout& InLayout);
	void PlaceOnPath();
	FVector2D GetIntersectionLocation(const FAtlantaCityLayout& InLayout, const FIntPoint& Intersection) const;
	float GetWaitDistance(const FAtlantaCityLayout& InLayout) const;

	// Client presentation.
	UFUNCTION()
	void OnRep_NetState();
	void FollowNetState(float DeltaSeconds);

	void BuildBody();

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UBoxComponent> Collision;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	/** Paint and body shape; fixed for the car's lifetime. */
	UPROPERTY(Replicated)
	uint8 Style = 0;

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FAtlantaVehicleNetState NetState;

	// --- Server route state -------------------------------------------------------------------
	/** Intersection the car is driving towards (or through, while turning). */
	FIntPoint Target = FIntPoint::ZeroValue;
	int32 Heading = 0;
	/** Heading after the next intersection. */
	int32 NextHeading = 0;
	int32 Lane = 1;
	/** Pieces of the current leg: one for a street segment, up to three through an intersection. */
	TArray<FAtlantaTrafficCurve, TInlineAllocator<3>> Pieces;
	int32 PieceIndex = 0;
	float PieceT = 0.f;
	bool bTurning = false;
	/** Decided to clear the intersection on amber; no longer stops for this light. */
	bool bCommittedToSignal = false;
	float Speed = 0.f;
	float CruiseSpeed = 1100.f;
	float ObstacleSpeedLimit = 0.f;
	float ScanCooldown = 0.f;
	/** Seconds another car has kept this one stopped while it should be moving. */
	float BlockedSeconds = 0.f;
	/** While positive, other cars are ignored: breaks the rare standoff inside an intersection. */
	float IgnoreVehiclesSeconds = 0.f;
	bool bBlockedByVehicle = false;
	bool bShouldBeMoving = true;
	FRandomStream RouteRng;

	// --- Client presentation state ------------------------------------------------------------
	double NetStateArrivalTime = 0.0;
	bool bHasNetState = false;
};

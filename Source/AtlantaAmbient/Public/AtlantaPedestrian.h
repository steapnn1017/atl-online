#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AtlantaPedestrian.generated.h"

class USceneComponent;
class UStaticMeshComponent;
struct FAtlantaCityLayout;

/** What a pedestrian is doing; the server walks it through these in order. */
enum class EAtlantaWalkPhase : uint8
{
	/** Walking the sidewalk ring of a block towards its next corner. */
	Sidewalk,
	/** Stepping from the corner to the curb at the crosswalk. */
	ToCurb,
	/** Standing at the curb until the traffic alongside has green long enough to cross. */
	WaitForSignal,
	/** On the crosswalk. */
	Crossing,
	/** From the far curb to the neighbouring block's sidewalk ring. */
	Rejoin
};

/**
 * An ambient pedestrian.
 *
 * The server walks it around the sidewalk ring of a block, and at corners it sometimes crosses to
 * the neighbouring block on the crosswalk. It only steps off the curb while the traffic moving
 * alongside it has green with enough time left to reach the other side, and never crosses out of
 * the district. Movement goes through the character movement component with RVO avoidance, so
 * pedestrians sidestep each other, and replicates like any character.
 *
 * The body is the shared mannequin (AtlantaCharacterAppearance) when the content pack is
 * installed, otherwise a primitive figure in one of several clothing colours.
 */
UCLASS(NotPlaceable, Transient)
class ATLANTAAMBIENT_API AAtlantaPedestrian : public ACharacter
{
	GENERATED_BODY()

public:
	explicit AAtlantaPedestrian(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Server, between SpawnActorDeferred and FinishSpawning: start on side Side (0 north, 1 east,
	 * 2 south, 3 west) of the sidewalk ring of block (InRow, InCol), Fraction of the way along it,
	 * walking clockwise or not. Returns the location to spawn at.
	 */
	FVector InitWalk(const FAtlantaCityLayout& InLayout, int32 InRow, int32 InCol, int32 Side, float Fraction,
		bool bInClockwise, int32 WalkSeed, uint8 InLook);

	/** Number of clothing combinations InitWalk accepts. */
	static constexpr int32 LookCount = 18;

private:
	UFUNCTION()
	void OnRep_Look();
	void ApplyLook();

	void SimulateServer(float DeltaSeconds);
	void SetWaypoint(const FVector2D& NewWaypoint);
	void ArriveAtWaypoint(const FAtlantaCityLayout& InLayout);
	/** Picks a street to cross at the current corner. False when it borders the district edge. */
	bool PlanCrossing(const FAtlantaCityLayout& InLayout);
	void RecoverFromStuck(const FAtlantaCityLayout& InLayout);

	/** Clothing combination; drives the primitive body's colours. */
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	uint8 Look = 0;

	/** Primitive stand-in figure, pivot at the feet. Hidden when a mannequin is installed. */
	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<USceneComponent> FallbackBody;

	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<UStaticMeshComponent> FallbackLegs;

	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<UStaticMeshComponent> FallbackTorso;

	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<UStaticMeshComponent> FallbackHead;

	bool bUsingFallbackBody = false;

	// --- Server walking state -----------------------------------------------------------------
	EAtlantaWalkPhase Phase = EAtlantaWalkPhase::Sidewalk;
	int32 BlockRow = 0;
	int32 BlockCol = 0;
	/** Ring corner walked towards (0 NE, 1 SE, 2 SW, 3 NW), or stood at before crossing. */
	int32 Corner = 0;
	bool bClockwise = true;
	/** Set after a crossing so the next corner is walked past instead of crossing straight back. */
	bool bJustCrossed = false;

	/** The current crossing: along north-south (X) or east-west, where to, and where it ends. */
	bool bCrossAlongX = false;
	int32 CrossRow = 0;
	int32 CrossCol = 0;
	int32 RejoinCorner = 0;
	FVector2D FarCurb = FVector2D::ZeroVector;

	FVector2D Waypoint = FVector2D::ZeroVector;
	float BestDistance = 0.f;
	float StuckSeconds = 0.f;
	FRandomStream WalkRng;
};

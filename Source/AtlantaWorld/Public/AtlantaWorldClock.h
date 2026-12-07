#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaWorldClock.generated.h"

/**
 * Time in the city: the time of day (day/night cycle) and the traffic signal cycle.
 *
 * Both derive from the server's world time, which AGameStateBase already keeps in sync on every
 * client, so no machine ever simulates them and they agree everywhere without per-frame
 * replication. The clock actor only replicates the anchor (what time of day it was at which
 * server time, and how long a day lasts), which changes only when the server sets the time.
 */
UCLASS(NotPlaceable, Transient)
class ATLANTAWORLD_API AAtlantaWorldClock : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaWorldClock();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	/** Server: sets the current time of day (hours, 0-24). The day length is kept. */
	void SetTimeOfDay(float Hours);

	/** Server: how many real seconds one in-game day lasts. Keeps the current time of day. */
	void SetDayLength(float Seconds);

	/** Current time of day in hours, [0, 24). */
	float GetTimeOfDay() const;

	/** Server world time as every machine sees it (synchronized by the game state). */
	static double GetServerTime(const UWorld* World);

	/** Hours at ServerTime for a given anchor. Shared by the clock and the subsystem's fallback. */
	static float EvaluateTimeOfDay(float InHoursAtReference, double InReferenceServerTime, float InDayLengthSeconds, double ServerTime);

private:
	UPROPERTY(Replicated)
	double ReferenceServerTime = 0.0;

	UPROPERTY(Replicated)
	float HoursAtReference = 12.f;

	UPROPERTY(Replicated)
	float DayLengthSeconds = 2880.f;
};

/** Sun position and darkness for a time of day. Times are hours, angles degrees. */
namespace AtlantaSky
{
	/** Late spring in Atlanta: the sun rises at 6:30 and sets at 20:30. */
	constexpr float SunriseHour = 6.5f;
	constexpr float SunsetHour = 20.5f;

	/** Height of the sun above the horizon; negative at night. */
	ATLANTAWORLD_API float GetSunElevation(float Hours);

	/**
	 * Yaw of the direction sunlight travels (world space, 0 = towards +X/north). The sun rises in
	 * the east, passes the south at midday and sets in the west.
	 */
	ATLANTAWORLD_API float GetSunLightYaw(float Hours);

	/** 0 in daylight, 1 at full night, smooth through dusk and dawn. Drives lamps and lit windows. */
	ATLANTAWORLD_API float GetNightAmount(float Hours);
}

/**
 * One fixed-time signal plan shared by every intersection: north-south traffic moves, then a
 * short all-red clearance, then east-west. Pedestrians cross a street while the traffic
 * parallel to them has green.
 */
enum class EAtlantaSignalPhase : uint8
{
	NorthSouthGo,
	NorthSouthAmber,
	NorthSouthClearance,
	EastWestGo,
	EastWestAmber,
	EastWestClearance
};

struct ATLANTAWORLD_API FAtlantaSignalState
{
	EAtlantaSignalPhase Phase = EAtlantaSignalPhase::NorthSouthGo;
	/** Seconds until the phase changes. */
	float TimeLeft = 0.f;

	/** Green for traffic travelling along north-south streets (bNorthSouth) or east-west streets. */
	bool IsGreen(bool bNorthSouth) const;
	bool IsAmber(bool bNorthSouth) const;
};

namespace AtlantaSignals
{
	constexpr float GreenSeconds = 22.f;
	constexpr float AmberSeconds = 3.f;
	constexpr float ClearanceSeconds = 2.f;
	constexpr float CycleSeconds = 2.f * (GreenSeconds + AmberSeconds + ClearanceSeconds);

	ATLANTAWORLD_API FAtlantaSignalState Evaluate(double ServerTime);
}

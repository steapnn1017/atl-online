#include "AtlantaWorldClock.h"

#include "AtlantaCitySettings.h"
#include "AtlantaCitySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** Highest sun of the day and lowest point at midnight (degrees). */
	constexpr float NoonElevation = 62.f;
	constexpr float MidnightDepth = 40.f;
	constexpr float SkyPi = static_cast<float>(UE_PI);

	/** Shortest allowed day, so a bad setting can never divide by zero or strobe the sky. */
	constexpr float MinDayLengthSeconds = 60.f;
}

AAtlantaWorldClock::AAtlantaWorldClock()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(false);
	// Only the anchor replicates and it rarely changes.
	SetNetUpdateFrequency(1.f);
}

void AAtlantaWorldClock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAtlantaWorldClock, ReferenceServerTime);
	DOREPLIFETIME(AAtlantaWorldClock, HoursAtReference);
	DOREPLIFETIME(AAtlantaWorldClock, DayLengthSeconds);
}

void AAtlantaWorldClock::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		// Anchored at server time 0 with the configured values: exactly what clients assume
		// before this actor reaches them, so their sky never jumps when it arrives.
		const UAtlantaCitySettings* Settings = GetDefault<UAtlantaCitySettings>();
		ReferenceServerTime = 0.0;
		HoursAtReference = FMath::Clamp(Settings->StartTimeOfDay, 0.f, 24.f);
		DayLengthSeconds = FMath::Max(Settings->DayLengthMinutes * 60.f, MinDayLengthSeconds);
	}

	if (UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(this))
	{
		CitySubsystem->RegisterClock(this);
	}
}

void AAtlantaWorldClock::SetTimeOfDay(float Hours)
{
	if (!HasAuthority() || !FMath::IsFinite(Hours))
	{
		return;
	}

	ReferenceServerTime = GetServerTime(GetWorld());
	HoursAtReference = FMath::Fmod(FMath::Fmod(Hours, 24.f) + 24.f, 24.f);
	ForceNetUpdate();
}

void AAtlantaWorldClock::SetDayLength(float Seconds)
{
	if (!HasAuthority() || !FMath::IsFinite(Seconds))
	{
		return;
	}

	// Re-anchor so changing the speed never makes the current time jump.
	const float CurrentHours = GetTimeOfDay();
	DayLengthSeconds = FMath::Max(Seconds, MinDayLengthSeconds);
	SetTimeOfDay(CurrentHours);
}

float AAtlantaWorldClock::GetTimeOfDay() const
{
	return EvaluateTimeOfDay(HoursAtReference, ReferenceServerTime, DayLengthSeconds, GetServerTime(GetWorld()));
}

double AAtlantaWorldClock::GetServerTime(const UWorld* World)
{
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

float AAtlantaWorldClock::EvaluateTimeOfDay(float InHoursAtReference, double InReferenceServerTime, float InDayLengthSeconds, double ServerTime)
{
	const double SafeDayLength = FMath::Max(static_cast<double>(InDayLengthSeconds), static_cast<double>(MinDayLengthSeconds));
	const double ElapsedHours = (ServerTime - InReferenceServerTime) * 24.0 / SafeDayLength;
	const double Hours = FMath::Fmod(static_cast<double>(InHoursAtReference) + ElapsedHours, 24.0);
	return static_cast<float>(Hours < 0.0 ? Hours + 24.0 : Hours);
}

float AtlantaSky::GetSunElevation(float Hours)
{
	const float DayLength = SunsetHour - SunriseHour;
	if (Hours >= SunriseHour && Hours <= SunsetHour)
	{
		const float DayFraction = (Hours - SunriseHour) / DayLength;
		return NoonElevation * FMath::Sin(SkyPi * DayFraction);
	}

	const float NightLength = 24.f - DayLength;
	const float HoursSinceSunset = FMath::Fmod(Hours - SunsetHour + 24.f, 24.f);
	return -MidnightDepth * FMath::Sin(SkyPi * HoursSinceSunset / NightLength);
}

float AtlantaSky::GetSunLightYaw(float Hours)
{
	// -90 at sunrise (light travels west), 0 at midday (north), +90 at sunset (east);
	// it keeps turning through the night so the motion never reverses.
	const float DayLength = SunsetHour - SunriseHour;
	const float HoursSinceSunrise = FMath::Fmod(Hours - SunriseHour + 24.f, 24.f);
	if (HoursSinceSunrise <= DayLength)
	{
		return -90.f + 180.f * HoursSinceSunrise / DayLength;
	}
	return 90.f + 180.f * (HoursSinceSunrise - DayLength) / (24.f - DayLength);
}

float AtlantaSky::GetNightAmount(float Hours)
{
	// Lamps come on as the sun drops below 4 degrees and are fully on 6 degrees under the horizon.
	const float Elevation = GetSunElevation(Hours);
	return FMath::SmoothStep(0.f, 1.f, (4.f - Elevation) / 10.f);
}

bool FAtlantaSignalState::IsGreen(bool bNorthSouth) const
{
	return Phase == (bNorthSouth ? EAtlantaSignalPhase::NorthSouthGo : EAtlantaSignalPhase::EastWestGo);
}

bool FAtlantaSignalState::IsAmber(bool bNorthSouth) const
{
	return Phase == (bNorthSouth ? EAtlantaSignalPhase::NorthSouthAmber : EAtlantaSignalPhase::EastWestAmber);
}

FAtlantaSignalState AtlantaSignals::Evaluate(double ServerTime)
{
	const float Durations[] = { GreenSeconds, AmberSeconds, ClearanceSeconds, GreenSeconds, AmberSeconds, ClearanceSeconds };

	double CycleTime = FMath::Fmod(ServerTime, static_cast<double>(CycleSeconds));
	if (CycleTime < 0.0)
	{
		CycleTime += CycleSeconds;
	}

	FAtlantaSignalState State;
	for (int32 PhaseIndex = 0; PhaseIndex < static_cast<int32>(UE_ARRAY_COUNT(Durations)); ++PhaseIndex)
	{
		if (CycleTime < Durations[PhaseIndex])
		{
			State.Phase = static_cast<EAtlantaSignalPhase>(PhaseIndex);
			State.TimeLeft = static_cast<float>(Durations[PhaseIndex] - CycleTime);
			return State;
		}
		CycleTime -= Durations[PhaseIndex];
	}

	// Only reachable through rounding at the very end of the cycle.
	State.Phase = EAtlantaSignalPhase::EastWestClearance;
	return State;
}

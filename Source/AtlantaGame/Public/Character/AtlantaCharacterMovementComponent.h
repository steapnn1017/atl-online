#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AtlantaCharacterMovementComponent.generated.h"

/** How the character is moving right now, for the HUD and animation. */
enum class EAtlantaGait : uint8
{
	Walk,
	Run,
	Sprint,
	Crouch,
	Airborne
};

/**
 * Character movement with walk, run and sprint speeds.
 *
 * Sprint and walk are requests made by the owning client. They travel with every saved move as
 * custom compressed flags, so the client predicts the speed change and the server replays the
 * same moves: no extra RPCs, and no corrections when the speed changes.
 */
UCLASS()
class ATLANTAGAME_API UAtlantaCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UAtlantaCharacterMovementComponent();

	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	void SetWantsToSprint(bool bSprint) { bWantsToSprint = bSprint; }
	void SetWantsToWalk(bool bWalk) { bWantsToWalk = bWalk; }
	bool WantsToSprint() const { return bWantsToSprint; }
	bool WantsToWalk() const { return bWantsToWalk; }

	EAtlantaGait GetGait() const;

	UPROPERTY(EditDefaultsOnly, Category = "Atlanta Movement", meta = (ClampMin = "0", Units = "cm/s"))
	float WalkSpeed = 180.f;

	UPROPERTY(EditDefaultsOnly, Category = "Atlanta Movement", meta = (ClampMin = "0", Units = "cm/s"))
	float RunSpeed = 420.f;

	UPROPERTY(EditDefaultsOnly, Category = "Atlanta Movement", meta = (ClampMin = "0", Units = "cm/s"))
	float SprintSpeed = 680.f;

protected:
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

private:
	bool bWantsToSprint = false;
	bool bWantsToWalk = false;
};

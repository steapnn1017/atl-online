#include "Character/AtlantaCharacterMovementComponent.h"

#include "GameFramework/Character.h"

namespace
{
	/** A saved move that also remembers the sprint and walk requests made during it. */
	class FAtlantaSavedMove : public FSavedMove_Character
	{
	public:
		virtual void Clear() override
		{
			FSavedMove_Character::Clear();
			bSavedWantsToSprint = false;
			bSavedWantsToWalk = false;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			uint8 Flags = FSavedMove_Character::GetCompressedFlags();
			if (bSavedWantsToSprint)
			{
				Flags |= FLAG_Custom_0;
			}
			if (bSavedWantsToWalk)
			{
				Flags |= FLAG_Custom_1;
			}
			return Flags;
		}

		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
		{
			const FAtlantaSavedMove* NewAtlantaMove = static_cast<const FAtlantaSavedMove*>(NewMove.Get());
			if (bSavedWantsToSprint != NewAtlantaMove->bSavedWantsToSprint || bSavedWantsToWalk != NewAtlantaMove->bSavedWantsToWalk)
			{
				return false;
			}
			return FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
		}

		virtual void SetMoveFor(ACharacter* MovingCharacter, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			FSavedMove_Character::SetMoveFor(MovingCharacter, InDeltaTime, NewAccel, ClientData);
			if (const UAtlantaCharacterMovementComponent* Movement = Cast<UAtlantaCharacterMovementComponent>(MovingCharacter->GetCharacterMovement()))
			{
				bSavedWantsToSprint = Movement->WantsToSprint();
				bSavedWantsToWalk = Movement->WantsToWalk();
			}
		}

		virtual void PrepMoveFor(ACharacter* MovingCharacter) override
		{
			FSavedMove_Character::PrepMoveFor(MovingCharacter);
			if (UAtlantaCharacterMovementComponent* Movement = Cast<UAtlantaCharacterMovementComponent>(MovingCharacter->GetCharacterMovement()))
			{
				Movement->SetWantsToSprint(bSavedWantsToSprint);
				Movement->SetWantsToWalk(bSavedWantsToWalk);
			}
		}

		bool bSavedWantsToSprint = false;
		bool bSavedWantsToWalk = false;
	};

	class FAtlantaNetworkPredictionData : public FNetworkPredictionData_Client_Character
	{
	public:
		explicit FAtlantaNetworkPredictionData(const UCharacterMovementComponent& ClientMovement)
			: FNetworkPredictionData_Client_Character(ClientMovement)
		{
		}

		virtual FSavedMovePtr AllocateNewMove() override
		{
			return FSavedMovePtr(new FAtlantaSavedMove());
		}
	};
}

UAtlantaCharacterMovementComponent::UAtlantaCharacterMovementComponent()
{
	MaxWalkSpeed = RunSpeed;
	MaxWalkSpeedCrouched = 200.f;
	MinAnalogWalkSpeed = 20.f;
	BrakingDecelerationWalking = 2000.f;
	JumpZVelocity = 460.f;
	AirControl = 0.3f;
	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 540.f, 0.f);
	bCanWalkOffLedgesWhenCrouching = true;
	GetNavAgentPropertiesRef().bCanCrouch = true;
	SetCrouchedHalfHeight(60.f);
}

float UAtlantaCharacterMovementComponent::GetMaxSpeed() const
{
	if ((MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking) && !IsCrouching())
	{
		if (bWantsToSprint)
		{
			return SprintSpeed;
		}
		return bWantsToWalk ? WalkSpeed : RunSpeed;
	}
	return Super::GetMaxSpeed();
}

EAtlantaGait UAtlantaCharacterMovementComponent::GetGait() const
{
	if (IsFalling())
	{
		return EAtlantaGait::Airborne;
	}
	if (IsCrouching())
	{
		return EAtlantaGait::Crouch;
	}
	if (bWantsToSprint)
	{
		return EAtlantaGait::Sprint;
	}
	return bWantsToWalk ? EAtlantaGait::Walk : EAtlantaGait::Run;
}

FNetworkPredictionData_Client* UAtlantaCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UAtlantaCharacterMovementComponent* MutableThis = const_cast<UAtlantaCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FAtlantaNetworkPredictionData(*this);
	}
	return ClientPredictionData;
}

void UAtlantaCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	// On the server this is where the client's requests arrive; the speeds they select are
	// fixed server-side values, so a modified client can only choose between them.
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToWalk = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Pawn.h"
#include "AtlantaDrivableVehicle.generated.h"

class AAtlantaCharacter;
class APlayerState;
class UAtlantaInteractableComponent;
class UBoxComponent;
class UCameraComponent;
class USpringArmComponent;
class UStaticMesh;
struct FInputActionValue;

/** Pose and speed sent to everyone who only watches the car. */
USTRUCT()
struct ATLANTAGAME_API FAtlantaVehicleNetState
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize10 Location = FVector::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;

	/** Signed speed along the car's nose, cm/s (negative when reversing). */
	UPROPERTY()
	float Speed = 0.f;
};

/**
 * A car a player can get into and drive.
 *
 * The handling is an arcade model, not a physics simulation: throttle, brakes and reverse act on
 * the speed along the nose, steering follows a simple bicycle model, and sideways speed is bled off
 * by tyre grip (much less with the handbrake held, so the car slides). The body moves with swept
 * collision and slides along what it hits; its box floats 20 cm above the road so kerbs pass under
 * it, and a downward trace keeps it on the ground.
 *
 * Networking: the driver's machine simulates and sends its pose to the server about 20 times a
 * second. The server checks every pose against the top speed and against static geometry and sends
 * a correction when it does not fit; everyone else follows the replicated pose smoothly. A listen
 * host or standalone player simulates directly on the server.
 *
 * Entering and leaving run on the server: the character is hidden, attached to the car and the
 * controller possesses the car; on exit the character is placed beside the car and possessed again.
 * A car with an owner can only be driven by that owner; a car without one (a loaner) by anyone.
 */
UCLASS()
class ATLANTAGAME_API AAtlantaDrivableVehicle : public APawn
{
	GENERATED_BODY()

public:
	AAtlantaDrivableVehicle();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

	/** Server, right after spawning: what the car is, its paint and who may drive it (null = anyone). */
	void ConfigureVehicle(FName InVehicleId, const FText& InDisplayName, uint8 InStyle, APlayerState* InOwnerState);

	FName GetVehicleId() const { return VehicleId; }
	bool HasOwnerPlayer() const { return bHasOwner; }
	bool IsOwnedBy(const APlayerState* InPlayerState) const;
	/** True for an owned car whose owner has left the game. */
	bool IsOwnerGone() const { return bHasOwner && !OwnerPlayerState.IsValid(); }
	AAtlantaCharacter* GetDriver() const { return Driver; }
	bool HasDriver() const { return Driver != nullptr; }

	/** Signed speed in km/h as this machine sees it. */
	float GetSpeedKmh() const;

	/** Slow enough for the driver to get out (the HUD shows the prompt only then). */
	bool IsSlowEnoughToExit() const;

	/** Server: puts the character in the driver's seat. False when the seat is taken or they may not drive it. */
	bool TryEnter(AAtlantaCharacter* Character);

	/** Server: lets the driver out beside the car. False while moving too fast or with no free spot. */
	bool TryExit();

	/**
	 * Server, when the driver's player leaves the game: takes the hidden driver out of the car
	 * without possessing it again, so the caller can remove it. The car stays parked.
	 */
	AAtlantaCharacter* RemoveDriverForLogout();

	/** Local driver: lets go of throttle, steering and handbrake (the menu took over the controls). */
	void ReleaseHeldInput();

	/** Server: drops the car on the ground under its current location. */
	void SnapToGround();

protected:
	virtual void BeginPlay() override;

private:
	// Input (local driver only).
	void HandleDriveInput(const FInputActionValue& Value);
	void HandleDriveInputReleased(const FInputActionValue& Value);
	void HandleLookInput(const FInputActionValue& Value);
	void HandleHandbrakePressed();
	void HandleHandbrakeReleased();
	void HandleExitPressed();
	bool IsDriverMenuOpen() const;

	/** One step of the arcade model plus the swept move. Used by whoever simulates. */
	void Simulate(float DeltaSeconds);
	void MoveBody(const FVector& Delta);
	void FollowGround(float DeltaSeconds);
	void FollowNetState(float DeltaSeconds);
	void UpdateCamera(float DeltaSeconds);
	float GetLocalForwardSpeed() const;
	void WriteNetState();

	/** Server: validates a pose sent by the driver's machine. */
	bool IsMoveAcceptable(const FVector& NewLocation, float NewSpeed) const;
	bool FindExitLocation(const AAtlantaCharacter* Character, FVector& OutLocation) const;
	void RestoreCharacter(AAtlantaCharacter* Character, const FVector& Location, float FacingYaw) const;
	void RefreshPrompt();
	void BuildBody();

	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* InInteractable, APawn* InstigatorPawn);

	UFUNCTION(Server, Unreliable)
	void ServerSubmitMove(FVector_NetQuantize10 InLocation, float InYaw, float InSpeed);

	UFUNCTION(Server, Reliable)
	void ServerRequestExit();

	UFUNCTION(Client, Reliable)
	void ClientCorrectMove(FVector_NetQuantize10 InLocation, float InYaw);

	UFUNCTION()
	void OnRep_Appearance();

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UBoxComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** "Drive" prompt by the driver's door. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UAtlantaInteractableComponent> DriveInteraction;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CylinderMesh;

	// Handling. Speeds in cm/s, accelerations in cm/s².

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "100"))
	float MaxForwardSpeed = 2800.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "100"))
	float MaxReverseSpeed = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float Acceleration = 900.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float BrakeDeceleration = 2200.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float ReverseAcceleration = 500.f;

	/** Slowing down with no pedal pressed. */
	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float CoastDeceleration = 350.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float HandbrakeDeceleration = 900.f;

	/** How fast sideways speed is bled off, per second (higher = more grip). */
	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float TyreGrip = 9.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float HandbrakeGrip = 1.2f;

	/** Front wheel lock at a standstill and at top speed (degrees). */
	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "1", ClampMax = "60"))
	float MaxSteerAngleSlow = 34.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "1", ClampMax = "60"))
	float MaxSteerAngleFast = 9.f;

	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "50"))
	float Wheelbase = 290.f;

	/** The driver can only get out below this speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Handling", meta = (ClampMin = "0"))
	float MaxExitSpeed = 420.f;

	// Replicated identity.

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	uint8 Style = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FName VehicleId = NAME_None;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FText DisplayName;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FString OwnerName;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	bool bHasOwner = false;

	/** Skipped for the driver, who simulates the car itself. */
	UPROPERTY(Replicated)
	FAtlantaVehicleNetState NetState;

	/** Replicated so every machine knows the seat is taken. */
	UPROPERTY(Replicated)
	TObjectPtr<AAtlantaCharacter> Driver;

	/** Server only. */
	TWeakObjectPtr<APlayerState> OwnerPlayerState;

	// Simulation state (whoever simulates).
	FVector2D PlanarVelocity = FVector2D::ZeroVector;
	float SimYaw = 0.f;
	float SteerAngle = 0.f;
	float VerticalSpeed = 0.f;
	FVector LastGroundedLocation = FVector::ZeroVector;

	// Input (local driver).
	FVector2D DriveInput = FVector2D::ZeroVector;
	bool bHandbrakeHeld = false;

	/** The camera follows the control rotation; it swings back behind the car once the mouse rests. */
	float SecondsSinceLook = 10.f;

	// Networking.
	float SecondsSinceMoveSent = 0.f;
	double LastAcceptedMoveTime = 0.0;
	double LastCorrectionTime = -1.0;
	FVector LastAcceptedLocation = FVector::ZeroVector;
	bool bBodyBuilt = false;
};

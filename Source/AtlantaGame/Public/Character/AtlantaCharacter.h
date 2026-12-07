#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AtlantaCharacter.generated.h"

class UAtlantaCharacterMovementComponent;
class UAtlantaHealthComponent;
class UAtlantaInteractorComponent;
class UCameraComponent;
class USceneComponent;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

/**
 * The player character: third-person camera, walk / run / sprint / crouch / jump, interaction
 * and health.
 *
 * Movement goes through UAtlantaCharacterMovementComponent (predicted by the client, simulated
 * again by the server). Health and death are decided on the server, including fall damage on
 * landing. The body is the mannequin named in UAtlantaGameSettings when the Third Person content
 * pack is installed, otherwise a plain primitive figure.
 */
UCLASS()
class ATLANTAGAME_API AAtlantaCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	explicit AAtlantaCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostInitializeComponents() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Landed(const FHitResult& Hit) override;

	UAtlantaCharacterMovementComponent* GetAtlantaMovement() const;
	UAtlantaHealthComponent* GetHealthComponent() const { return HealthComponent; }
	UAtlantaInteractorComponent* GetInteractor() const { return Interactor; }
	bool IsDead() const;

	/** Server: the server world time at which this character's player respawns. */
	void SetRespawnTime(double ServerWorldTime) { RespawnTime = ServerWorldTime; }
	/** Server world time of the respawn, or 0 while none is scheduled. */
	double GetRespawnTime() const { return RespawnTime; }

	/** Lets go of held actions (sprint, jump) when a menu takes over the controls. */
	void ReleaseHeldActions();

protected:
	virtual void BeginPlay() override;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartJump();
	void StopJump();
	void StartSprint();
	void StopSprint();
	void ToggleWalk();
	void ToggleCrouch();
	void Interact();

	/** False while dead or while the player's menu is open. */
	bool CanAct() const;
	bool IsMenuOpen() const;

	/** Loads the configured mannequin, or keeps the primitive body when there is none. */
	void ApplyAppearance();
	void ApplyFallbackMaterials();

	UFUNCTION()
	void HandleDied(UAtlantaHealthComponent* DeadHealth, AActor* DamageCauser);

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, Category = "Gameplay")
	TObjectPtr<UAtlantaInteractorComponent> Interactor;

	UPROPERTY(VisibleAnywhere, Category = "Gameplay")
	TObjectPtr<UAtlantaHealthComponent> HealthComponent;

	/** Primitive stand-in figure, pivot at the feet. Hidden when a mannequin mesh is available. */
	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<USceneComponent> FallbackBody;

	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<UStaticMeshComponent> FallbackTorso;

	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<UStaticMeshComponent> FallbackHead;

	/** Marks the front of the primitive head, so the facing direction reads at a glance. */
	UPROPERTY(VisibleAnywhere, Category = "Appearance")
	TObjectPtr<UStaticMeshComponent> FallbackVisor;

	/** Landing faster than this (downwards) hurts. */
	UPROPERTY(EditDefaultsOnly, Category = "Gameplay|Falling", meta = (ClampMin = "0", Units = "cm/s"))
	float FallDamageMinSpeed = 1100.f;

	/** Landing at this speed or faster is fatal. */
	UPROPERTY(EditDefaultsOnly, Category = "Gameplay|Falling", meta = (ClampMin = "0", Units = "cm/s"))
	float FallDamageLethalSpeed = 2000.f;

	UPROPERTY(Replicated)
	double RespawnTime = 0.0;

	bool bUsingFallbackBody = false;
};

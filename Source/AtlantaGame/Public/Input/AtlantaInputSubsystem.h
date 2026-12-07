#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "AtlantaInputSubsystem.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Creates the player's input actions and default bindings in C++ when the local player is
 * created, so the project needs no input assets. The player controller and the character bind
 * to the actions exposed here.
 *
 * Keyboard and mouse: WASD move, mouse look, Space jump, Left Shift sprint (hold), Caps Lock walk
 * (toggle), C or Left Ctrl crouch (toggle), E interact, Esc or P menu.
 * Gamepad: left stick move, right stick look, A jump, left stick click sprint, B crouch,
 * X interact, Start menu.
 */
UCLASS()
class ATLANTAGAME_API UAtlantaInputSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Registers the default mapping context with this player's Enhanced Input subsystem. Safe to call repeatedly. */
	void ApplyDefaultMappings();

	const UInputAction* GetMoveAction() const { return MoveAction; }
	const UInputAction* GetLookAction() const { return LookAction; }
	const UInputAction* GetJumpAction() const { return JumpAction; }
	const UInputAction* GetSprintAction() const { return SprintAction; }
	const UInputAction* GetWalkAction() const { return WalkAction; }
	const UInputAction* GetCrouchAction() const { return CrouchAction; }
	const UInputAction* GetInteractAction() const { return InteractAction; }
	const UInputAction* GetMenuAction() const { return MenuAction; }

private:
	UInputAction* CreateAction(const TCHAR* ActionName, EInputActionValueType ValueType);
	void BuildDefaultMappings();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> WalkAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;
};

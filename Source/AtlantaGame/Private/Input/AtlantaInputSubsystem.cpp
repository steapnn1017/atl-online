#include "Input/AtlantaInputSubsystem.h"

#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	/** Appends a new modifier of the given type to a key mapping and returns it for tuning. */
	template <typename TModifier>
	TModifier* AtlantaAddInputModifier(FEnhancedActionKeyMapping& Mapping, UObject* Outer)
	{
		TModifier* Modifier = NewObject<TModifier>(Outer);
		Mapping.Modifiers.Add(Modifier);
		return Modifier;
	}
}

void UAtlantaInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	MoveAction = CreateAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = CreateAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = CreateAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	SprintAction = CreateAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	WalkAction = CreateAction(TEXT("IA_Walk"), EInputActionValueType::Boolean);
	CrouchAction = CreateAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	InteractAction = CreateAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
	MenuAction = CreateAction(TEXT("IA_Menu"), EInputActionValueType::Boolean);

	BuildDefaultMappings();
}

void UAtlantaInputSubsystem::ApplyDefaultMappings()
{
	UEnhancedInputLocalPlayerSubsystem* EnhancedInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (EnhancedInput && MappingContext && !EnhancedInput->HasMappingContext(MappingContext))
	{
		EnhancedInput->AddMappingContext(MappingContext, 0);
	}
}

UInputAction* UAtlantaInputSubsystem::CreateAction(const TCHAR* ActionName, EInputActionValueType ValueType)
{
	UInputAction* Action = NewObject<UInputAction>(this, ActionName);
	Action->ValueType = ValueType;
	return Action;
}

void UAtlantaInputSubsystem::BuildDefaultMappings()
{
	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_AtlantaDefault"));
	MappingContext = Context;

	// Move is (right, forward). A key reads 1 on X, so W and S are swizzled onto Y; S and A are
	// negated (negating the zero axes changes nothing).
	AtlantaAddInputModifier<UInputModifierSwizzleAxis>(Context->MapKey(MoveAction, EKeys::W), Context);
	{
		FEnhancedActionKeyMapping& Backward = Context->MapKey(MoveAction, EKeys::S);
		AtlantaAddInputModifier<UInputModifierSwizzleAxis>(Backward, Context);
		AtlantaAddInputModifier<UInputModifierNegate>(Backward, Context);
	}
	Context->MapKey(MoveAction, EKeys::D);
	AtlantaAddInputModifier<UInputModifierNegate>(Context->MapKey(MoveAction, EKeys::A), Context);
	AtlantaAddInputModifier<UInputModifierDeadZone>(Context->MapKey(MoveAction, EKeys::Gamepad_Left2D), Context);

	// Look is (yaw, pitch) in degrees; up on the mouse or the stick looks up. DefaultInput.ini
	// turns the legacy controller input scales off, so these values are the whole sensitivity:
	// the mouse turns 0.175 degrees per count (0.07 axis sensitivity x 2.5), the stick turns at up
	// to 170 / 120 degrees per second.
	AtlantaAddInputModifier<UInputModifierScalar>(Context->MapKey(LookAction, EKeys::Mouse2D), Context)->Scalar = FVector(2.5, 2.5, 1.0);
	{
		FEnhancedActionKeyMapping& Stick = Context->MapKey(LookAction, EKeys::Gamepad_Right2D);
		AtlantaAddInputModifier<UInputModifierDeadZone>(Stick, Context);
		AtlantaAddInputModifier<UInputModifierScalar>(Stick, Context)->Scalar = FVector(170.0, 120.0, 1.0);
		AtlantaAddInputModifier<UInputModifierScaleByDeltaTime>(Stick, Context);
	}

	const auto MapKeys = [Context](const UInputAction* Action, std::initializer_list<FKey> Keys)
	{
		for (const FKey& Key : Keys)
		{
			Context->MapKey(Action, Key);
		}
	};
	MapKeys(JumpAction, { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	MapKeys(SprintAction, { EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick });
	MapKeys(WalkAction, { EKeys::CapsLock });
	MapKeys(CrouchAction, { EKeys::C, EKeys::LeftControl, EKeys::Gamepad_FaceButton_Right });
	MapKeys(InteractAction, { EKeys::E, EKeys::Gamepad_FaceButton_Left });
	// Esc ends Play In Editor sessions, so P opens the menu there.
	MapKeys(MenuAction, { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right });
}

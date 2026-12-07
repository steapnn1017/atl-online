#include "Character/AtlantaCharacter.h"

#include "AtlantaGameLog.h"
#include "AtlantaGameMode.h"
#include "AtlantaGameSettings.h"
#include "AtlantaInteractorComponent.h"
#include "AtlantaPlayerController.h"
#include "AtlantaSurfaces.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Character/AtlantaCharacterMovementComponent.h"
#include "Character/AtlantaHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Input/AtlantaInputSubsystem.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** One part of the primitive body: an engine basic shape (100 cm), no collision. */
	void AtlantaSetupBodyPart(UStaticMeshComponent* Part, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FVector& Size)
	{
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Size / 100.0);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	}
}

AAtlantaCharacter::AAtlantaCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UAtlantaCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);

	// The camera follows the controller; the body turns towards where it moves.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 330.f;
	CameraBoom->SocketOffset = FVector(0.0, 45.0, 55.0);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(80.f);

	Interactor = CreateDefaultSubobject<UAtlantaInteractorComponent>(TEXT("Interactor"));
	HealthComponent = CreateDefaultSubobject<UAtlantaHealthComponent>(TEXT("Health"));

	// Mannequin placement: feet on the capsule bottom, facing +X.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -90.0), FRotator(0.f, -90.f, 0.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));

	FallbackBody = CreateDefaultSubobject<USceneComponent>(TEXT("FallbackBody"));
	FallbackBody->SetupAttachment(GetCapsuleComponent());
	FallbackBody->SetRelativeLocation(FVector(0.0, 0.0, -90.0));

	FallbackTorso = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackTorso"));
	AtlantaSetupBodyPart(FallbackTorso, FallbackBody, CylinderFinder.Object, FVector(0.0, 0.0, 70.0), FVector(52.0, 52.0, 140.0));

	FallbackHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackHead"));
	AtlantaSetupBodyPart(FallbackHead, FallbackBody, SphereFinder.Object, FVector(0.0, 0.0, 157.0), FVector(30.0, 30.0, 30.0));

	FallbackVisor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackVisor"));
	AtlantaSetupBodyPart(FallbackVisor, FallbackBody, CubeFinder.Object, FVector(13.0, 0.0, 160.0), FVector(8.0, 20.0, 7.0));
}

void AAtlantaCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAtlantaCharacter, RespawnTime);
}

void AAtlantaCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	ApplyAppearance();
}

void AAtlantaCharacter::BeginPlay()
{
	Super::BeginPlay();

	HealthComponent->OnDied.AddDynamic(this, &AAtlantaCharacter::HandleDied);

	if (bUsingFallbackBody && GetNetMode() != NM_DedicatedServer)
	{
		ApplyFallbackMaterials();
	}
}

UAtlantaCharacterMovementComponent* AAtlantaCharacter::GetAtlantaMovement() const
{
	return CastChecked<UAtlantaCharacterMovementComponent>(GetCharacterMovement());
}

bool AAtlantaCharacter::IsDead() const
{
	return HealthComponent && HealthComponent->IsDead();
}

void AAtlantaCharacter::ApplyAppearance()
{
	const UAtlantaGameSettings* Settings = GetDefault<UAtlantaGameSettings>();

	USkeletalMesh* BodyMesh = nullptr;
	for (const FSoftObjectPath& MeshPath : Settings->CharacterMeshes)
	{
		BodyMesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (BodyMesh)
		{
			break;
		}
	}

	if (!BodyMesh)
	{
		bUsingFallbackBody = true;
		static bool bReportedFallback = false;
		if (!bReportedFallback)
		{
			bReportedFallback = true;
			UE_LOG(LogAtlantaGame, Log, TEXT("No character mesh from the Atlanta Game settings is installed; players use the primitive body. See BUILD.md."));
		}
		return;
	}

	GetMesh()->SetSkeletalMeshAsset(BodyMesh);
	for (const FSoftClassPath& AnimPath : Settings->CharacterAnimClasses)
	{
		if (UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, *AnimPath.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			GetMesh()->SetAnimInstanceClass(AnimClass);
			break;
		}
	}
	FallbackBody->SetVisibility(false, true);
}

void AAtlantaCharacter::ApplyFallbackMaterials()
{
	UMaterialInterface* BaseMaterial = AtlantaSurfaces::LoadBaseMaterial();
	FallbackTorso->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::BodyBone));
	FallbackHead->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::BodyBone));
	FallbackVisor->SetMaterial(0, AtlantaSurfaces::CreateMaterial(BaseMaterial, this, EAtlantaSurface::MetalDark));
}

void AAtlantaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UAtlantaInputSubsystem* InputSubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UAtlantaInputSubsystem>() : nullptr;
	if (!EnhancedInput || !InputSubsystem)
	{
		UE_LOG(LogAtlantaGame, Error, TEXT("%s: Enhanced Input is not available, the character cannot be controlled. Check Config/DefaultInput.ini."), *GetName());
		return;
	}

	InputSubsystem->ApplyDefaultMappings();

	EnhancedInput->BindAction(InputSubsystem->GetMoveAction(), ETriggerEvent::Triggered, this, &AAtlantaCharacter::Move);
	EnhancedInput->BindAction(InputSubsystem->GetLookAction(), ETriggerEvent::Triggered, this, &AAtlantaCharacter::Look);
	EnhancedInput->BindAction(InputSubsystem->GetJumpAction(), ETriggerEvent::Started, this, &AAtlantaCharacter::StartJump);
	EnhancedInput->BindAction(InputSubsystem->GetJumpAction(), ETriggerEvent::Completed, this, &AAtlantaCharacter::StopJump);
	EnhancedInput->BindAction(InputSubsystem->GetSprintAction(), ETriggerEvent::Started, this, &AAtlantaCharacter::StartSprint);
	EnhancedInput->BindAction(InputSubsystem->GetSprintAction(), ETriggerEvent::Completed, this, &AAtlantaCharacter::StopSprint);
	EnhancedInput->BindAction(InputSubsystem->GetWalkAction(), ETriggerEvent::Started, this, &AAtlantaCharacter::ToggleWalk);
	EnhancedInput->BindAction(InputSubsystem->GetCrouchAction(), ETriggerEvent::Started, this, &AAtlantaCharacter::ToggleCrouch);
	EnhancedInput->BindAction(InputSubsystem->GetInteractAction(), ETriggerEvent::Started, this, &AAtlantaCharacter::Interact);
}

bool AAtlantaCharacter::IsMenuOpen() const
{
	const AAtlantaPlayerController* AtlantaController = Cast<AAtlantaPlayerController>(GetController());
	return AtlantaController && AtlantaController->IsMenuOpen();
}

bool AAtlantaCharacter::CanAct() const
{
	return !IsDead() && !IsMenuOpen();
}

void AAtlantaCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller || !CanAct())
	{
		return;
	}

	// Value is (right, forward) relative to where the camera looks, ignoring its pitch.
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotationMatrix CameraYaw(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
	AddMovementInput(CameraYaw.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(CameraYaw.GetUnitAxis(EAxis::Y), Axis.X);
}

void AAtlantaCharacter::Look(const FInputActionValue& Value)
{
	// Looking around stays possible while dead; only the menu takes the camera away.
	if (IsMenuOpen())
	{
		return;
	}

	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AAtlantaCharacter::StartJump()
{
	if (CanAct())
	{
		Jump();
	}
}

void AAtlantaCharacter::StopJump()
{
	StopJumping();
}

void AAtlantaCharacter::StartSprint()
{
	if (!CanAct())
	{
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	GetAtlantaMovement()->SetWantsToSprint(true);
}

void AAtlantaCharacter::StopSprint()
{
	GetAtlantaMovement()->SetWantsToSprint(false);
}

void AAtlantaCharacter::ToggleWalk()
{
	if (CanAct())
	{
		UAtlantaCharacterMovementComponent* Movement = GetAtlantaMovement();
		Movement->SetWantsToWalk(!Movement->WantsToWalk());
	}
}

void AAtlantaCharacter::ToggleCrouch()
{
	if (!CanAct())
	{
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void AAtlantaCharacter::Interact()
{
	if (CanAct())
	{
		Interactor->TryInteract();
	}
}

void AAtlantaCharacter::ReleaseHeldActions()
{
	GetAtlantaMovement()->SetWantsToSprint(false);
	StopJumping();
}

void AAtlantaCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	// Server only: the movement component still holds the impact velocity at this point.
	if (!HasAuthority() || IsDead())
	{
		return;
	}

	const float ImpactSpeed = static_cast<float>(-GetCharacterMovement()->Velocity.Z);
	if (ImpactSpeed <= FallDamageMinSpeed)
	{
		return;
	}

	const float SpeedRange = FMath::Max(1.f, FallDamageLethalSpeed - FallDamageMinSpeed);
	const float Severity = FMath::Clamp((ImpactSpeed - FallDamageMinSpeed) / SpeedRange, 0.f, 1.f);
	HealthComponent->ApplyDamage(FMath::Lerp(10.f, HealthComponent->GetMaxHealth(), Severity), nullptr);
}

void AAtlantaCharacter::HandleDied(UAtlantaHealthComponent* DeadHealth, AActor* DamageCauser)
{
	UAtlantaCharacterMovementComponent* Movement = GetAtlantaMovement();
	Movement->SetWantsToSprint(false);
	Movement->StopMovementImmediately();
	Movement->DisableMovement();

	if (GetNetMode() != NM_DedicatedServer)
	{
		if (bUsingFallbackBody)
		{
			// Tip the figure over onto its front, resting on the ground.
			FallbackBody->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -64.0), FRotator(-90.f, 0.f, 0.f));
		}
		else if (GetMesh()->GetPhysicsAsset())
		{
			GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
			GetMesh()->SetSimulatePhysics(true);
		}
	}

	if (HasAuthority())
	{
		Interactor->SetInteractionBlocked(true);
		if (AAtlantaGameMode* GameMode = GetWorld()->GetAuthGameMode<AAtlantaGameMode>())
		{
			GameMode->HandleCharacterDied(this);
		}
	}
}

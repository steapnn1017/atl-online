#include "Vehicle/AtlantaDrivableVehicle.h"

#include "AtlantaCityActor.h"
#include "AtlantaCitySubsystem.h"
#include "AtlantaGameLog.h"
#include "AtlantaInteractableComponent.h"
#include "AtlantaPlayerController.h"
#include "AtlantaSurfaces.h"
#include "Camera/CameraComponent.h"
#include "Character/AtlantaCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpringArmComponent.h"
#include "Input/AtlantaInputSubsystem.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AtlantaDrivableVehicle"

namespace
{
	// Collision box of a sedan, cm.
	constexpr float DriveHalfLength = 228.f;
	constexpr float DriveHalfWidth = 94.f;
	constexpr float DriveHalfHeight = 55.f;
	/** Gap between the road and the bottom of the box; kerbs (15 cm) and wheel stops (12 cm) pass under it. */
	constexpr float DriveClearance = 20.f;
	/** Height of the actor origin (the box centre) above the ground. */
	constexpr float DriveRideHeight = DriveClearance + DriveHalfHeight;
	constexpr float DriveGravity = 980.f;
	/** The driver's machine sends its pose this often (seconds). */
	constexpr float DriveMoveSendInterval = 0.05f;
	/** Falling this far below the last ground puts the car back there. */
	constexpr float DriveFallLimit = 3000.f;
	/** Followers snap instead of gliding when they are this far behind. */
	constexpr float DriveSnapDistance = 800.f;
	constexpr float DriveCmPerSecondToKmh = 0.036f;

	const EAtlantaSurface DrivePaints[] = {
		EAtlantaSurface::CarPaintRed,
		EAtlantaSurface::CarPaintBlue,
		EAtlantaSurface::CarPaintSilver,
		EAtlantaSurface::CarPaintBlack,
		EAtlantaSurface::CarPaintWhite,
		EAtlantaSurface::CarPaintGreen,
	};

	/** The city's shared material for a surface, or a private one when the city is not built yet. */
	UMaterialInterface* DriveSurfaceMaterial(UObject* InOwner, EAtlantaSurface Surface)
	{
		if (const UAtlantaCitySubsystem* City = UAtlantaCitySubsystem::Get(InOwner))
		{
			if (AAtlantaCityActor* CityActor = City->GetCityActor())
			{
				if (UMaterialInstanceDynamic* Shared = CityActor->FindOrCreateSurfaceMaterial(Surface))
				{
					return Shared;
				}
			}
		}
		return AtlantaSurfaces::CreateMaterial(AtlantaSurfaces::LoadBaseMaterial(), InOwner, Surface);
	}

	/** One body part from an engine basic shape (100 cm, pivot at its centre). Center is measured from the road. */
	void DriveAddPart(AActor* Car, UStaticMesh* Mesh, EAtlantaSurface Surface, const FVector& Center, const FVector& Size,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (!Mesh)
		{
			return;
		}

		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Car);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(AtlantaSurfaces::GetLook(Surface).bCastShadow);
		Part->SetMaterial(0, DriveSurfaceMaterial(Car, Surface));
		Part->SetupAttachment(Car->GetRootComponent());
		Part->SetRelativeLocationAndRotation(Center - FVector(0.0, 0.0, DriveRideHeight), Rotation);
		Part->SetRelativeScale3D(Size / 100.0);
		Part->RegisterComponent();
		Car->AddInstanceComponent(Part);
	}

	FVector2D DriveForward(float YawDegrees)
	{
		const float YawRadians = FMath::DegreesToRadians(YawDegrees);
		return FVector2D(FMath::Cos(YawRadians), FMath::Sin(YawRadians));
	}
}

AAtlantaDrivableVehicle::AAtlantaDrivableVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(30.f);
	SetNetCullDistanceSquared(FMath::Square(30000.f));
	SetCanBeDamaged(false);

	// The car turns itself; the controller rotation only aims the chase camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	AutoPossessAI = EAutoPossessAI::Disabled;

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->InitBoxExtent(FVector(DriveHalfLength, DriveHalfWidth, DriveHalfHeight));
	Collision->SetMobility(EComponentMobility::Movable);
	Collision->SetCollisionObjectType(ECC_Vehicle);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	// Like the traffic cars: the third-person camera passes through instead of snapping in front of the car.
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(false);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Collision);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	CameraBoom->TargetArmLength = 620.f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;
	CameraBoom->bDoCollisionTest = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// By the driver's door (left side; +X is the nose, +Y the right side).
	DriveInteraction = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("DriveInteraction"));
	DriveInteraction->SetupAttachment(Collision);
	DriveInteraction->SetRelativeLocation(FVector(20.f, -(DriveHalfWidth + 10.f), 0.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> DriveCubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DriveCylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	CubeMesh = DriveCubeFinder.Object;
	CylinderMesh = DriveCylinderFinder.Object;
}

void AAtlantaDrivableVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAtlantaDrivableVehicle, Style);
	DOREPLIFETIME(AAtlantaDrivableVehicle, VehicleId);
	DOREPLIFETIME(AAtlantaDrivableVehicle, DisplayName);
	DOREPLIFETIME(AAtlantaDrivableVehicle, OwnerName);
	DOREPLIFETIME(AAtlantaDrivableVehicle, bHasOwner);
	DOREPLIFETIME(AAtlantaDrivableVehicle, Driver);
	DOREPLIFETIME_CONDITION(AAtlantaDrivableVehicle, NetState, COND_SkipOwner);
}

void AAtlantaDrivableVehicle::BeginPlay()
{
	Super::BeginPlay();

	SimYaw = GetActorRotation().Yaw;
	LastGroundedLocation = GetActorLocation();
	LastAcceptedLocation = GetActorLocation();

	if (HasAuthority())
	{
		DriveInteraction->OnInteracted.AddDynamic(this, &AAtlantaDrivableVehicle::HandleInteracted);
		WriteNetState();
	}

	BuildBody();
	RefreshPrompt();
}

void AAtlantaDrivableVehicle::ConfigureVehicle(FName InVehicleId, const FText& InDisplayName, uint8 InStyle, APlayerState* InOwnerState)
{
	if (!HasAuthority())
	{
		return;
	}

	VehicleId = InVehicleId;
	DisplayName = InDisplayName;
	Style = InStyle;
	OwnerPlayerState = InOwnerState;
	bHasOwner = InOwnerState != nullptr;
	OwnerName = InOwnerState ? InOwnerState->GetPlayerName() : FString();
	ForceNetUpdate();

	if (HasActorBegunPlay())
	{
		RefreshPrompt();
	}
}

bool AAtlantaDrivableVehicle::IsOwnedBy(const APlayerState* InPlayerState) const
{
	return bHasOwner && InPlayerState && OwnerPlayerState.Get() == InPlayerState;
}

float AAtlantaDrivableVehicle::GetLocalForwardSpeed() const
{
	return static_cast<float>(FVector2D::DotProduct(PlanarVelocity, DriveForward(SimYaw)));
}

float AAtlantaDrivableVehicle::GetSpeedKmh() const
{
	const float SpeedCm = IsLocallyControlled() ? GetLocalForwardSpeed() : NetState.Speed;
	return SpeedCm * DriveCmPerSecondToKmh;
}

bool AAtlantaDrivableVehicle::IsSlowEnoughToExit() const
{
	return FMath::Abs(GetSpeedKmh()) <= MaxExitSpeed * DriveCmPerSecondToKmh;
}

void AAtlantaDrivableVehicle::OnRep_Appearance()
{
	RefreshPrompt();
	if (HasActorBegunPlay())
	{
		BuildBody();
	}
}

void AAtlantaDrivableVehicle::RefreshPrompt()
{
	if (!DriveInteraction)
	{
		return;
	}

	const FText CarName = DisplayName.IsEmpty() ? LOCTEXT("GenericCarName", "car") : DisplayName;
	// The prompt is the same for everyone, so an owned car names its owner instead of saying "your".
	const FText Prompt = bHasOwner
		? FText::Format(LOCTEXT("DriveOwnedCar", "Drive {0} ({1}'s car)"), CarName, FText::FromString(OwnerName))
		: FText::Format(LOCTEXT("DriveCar", "Drive {0}"), CarName);
	DriveInteraction->SetPromptText(Prompt);
}

// ---------------------------------------------------------------------------------------------
// Entering and leaving (server)
// ---------------------------------------------------------------------------------------------

void AAtlantaDrivableVehicle::HandleInteracted(UAtlantaInteractableComponent* InInteractable, APawn* InstigatorPawn)
{
	TryEnter(Cast<AAtlantaCharacter>(InstigatorPawn));
}

bool AAtlantaDrivableVehicle::TryEnter(AAtlantaCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character) || Driver || Character->IsDead())
	{
		return false;
	}

	APlayerController* DriverController = Cast<APlayerController>(Character->GetController());
	if (!DriverController)
	{
		return false;
	}
	if (bHasOwner && !IsOwnedBy(Character->GetPlayerState()))
	{
		UE_LOG(LogAtlantaGame, Verbose, TEXT("%s: %s may not drive a car owned by %s."), *GetName(), *Character->GetName(), *OwnerName);
		return false;
	}

	const FVector StandingLocation = Character->GetActorLocation();
	const float StandingYaw = Character->GetActorRotation().Yaw;

	UCharacterMovementComponent* CharacterMovement = Character->GetCharacterMovement();
	CharacterMovement->StopMovementImmediately();
	CharacterMovement->DisableMovement();
	Character->SetActorEnableCollision(false);
	Character->AttachToComponent(Collision, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Character->SetActorHiddenInGame(true);

	Driver = Character;
	PlanarVelocity = FVector2D::ZeroVector;
	VerticalSpeed = 0.f;
	SteerAngle = 0.f;
	SimYaw = GetActorRotation().Yaw;

	DriverController->Possess(this);
	if (GetController() != DriverController)
	{
		// Possession was refused: put the character back where it stood.
		Driver = nullptr;
		RestoreCharacter(Character, StandingLocation, StandingYaw);
		DriverController->Possess(Character);
		UE_LOG(LogAtlantaGame, Warning, TEXT("%s: could not possess the car for %s."), *GetName(), *Character->GetName());
		return false;
	}

	DriveInteraction->SetInteractionEnabled(false);
	WriteNetState();
	ForceNetUpdate();
	UE_LOG(LogAtlantaGame, Log, TEXT("%s: %s got in."), *GetName(), *Character->GetName());
	return true;
}

bool AAtlantaDrivableVehicle::TryExit()
{
	if (!HasAuthority() || !Driver)
	{
		return false;
	}

	const float CurrentSpeed = IsLocallyControlled() ? GetLocalForwardSpeed() : NetState.Speed;
	if (FMath::Abs(CurrentSpeed) > MaxExitSpeed)
	{
		return false;
	}

	FVector ExitLocation;
	if (!FindExitLocation(Driver, ExitLocation))
	{
		UE_LOG(LogAtlantaGame, Verbose, TEXT("%s: no free spot to get out."), *GetName());
		return false;
	}

	AAtlantaCharacter* Leaving = Driver;
	AController* DrivingController = GetController();
	const float FacingYaw = GetActorRotation().Yaw;

	Driver = nullptr;
	PlanarVelocity = FVector2D::ZeroVector;
	VerticalSpeed = 0.f;
	RestoreCharacter(Leaving, ExitLocation, FacingYaw);

	if (DrivingController)
	{
		DrivingController->Possess(Leaving);
		if (APlayerController* LeavingPlayer = Cast<APlayerController>(DrivingController))
		{
			LeavingPlayer->ClientSetRotation(FRotator(-10.f, FacingYaw, 0.f));
		}
	}

	DriveInteraction->SetInteractionEnabled(true);
	WriteNetState();
	ForceNetUpdate();
	return true;
}

AAtlantaCharacter* AAtlantaDrivableVehicle::RemoveDriverForLogout()
{
	if (!HasAuthority() || !Driver)
	{
		return nullptr;
	}

	AAtlantaCharacter* Leaving = Driver;
	Driver = nullptr;
	Leaving->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	PlanarVelocity = FVector2D::ZeroVector;
	VerticalSpeed = 0.f;
	DriveInteraction->SetInteractionEnabled(true);
	WriteNetState();
	ForceNetUpdate();
	return Leaving;
}

bool AAtlantaDrivableVehicle::FindExitLocation(const AAtlantaCharacter* Character, FVector& OutLocation) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!World || !Capsule)
	{
		return false;
	}

	const float CapsuleRadius = Capsule->GetScaledCapsuleRadius();
	const float CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	const FVector Nose = Facing.Vector();
	const FVector RightSide = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	const float SideGap = DriveHalfWidth + CapsuleRadius + 25.f;
	const float EndGap = DriveHalfLength + CapsuleRadius + 25.f;

	// Driver's side first, then the passenger side, behind and in front.
	const FVector Offsets[] = { -RightSide * SideGap, RightSide * SideGap, -Nose * EndGap, Nose * EndGap };

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AtlantaVehicleExit), false, this);
	Params.AddIgnoredActor(Character);
	const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight);

	for (const FVector& Offset : Offsets)
	{
		FVector Candidate = GetActorLocation() + Offset;
		FHitResult GroundHit;
		if (!World->LineTraceSingleByObjectType(GroundHit, Candidate + FVector(0.f, 0.f, 150.f), Candidate - FVector(0.f, 0.f, 400.f),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			continue;
		}

		Candidate.Z = GroundHit.ImpactPoint.Z + CapsuleHalfHeight + 5.f;
		if (World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_Pawn, CapsuleShape, Params))
		{
			continue;
		}

		OutLocation = Candidate;
		return true;
	}
	return false;
}

void AAtlantaDrivableVehicle::RestoreCharacter(AAtlantaCharacter* Character, const FVector& Location, float FacingYaw) const
{
	Character->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Character->SetActorLocationAndRotation(Location, FRotator(0.f, FacingYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Character->SetActorHiddenInGame(false);
	Character->SetActorEnableCollision(true);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void AAtlantaDrivableVehicle::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	LastAcceptedLocation = GetActorLocation();
	LastAcceptedMoveTime = GetWorld()->GetTimeSeconds();
	SecondsSinceMoveSent = 0.f;
}

void AAtlantaDrivableVehicle::UnPossessed()
{
	Super::UnPossessed();

	DriveInput = FVector2D::ZeroVector;
	bHandbrakeHeld = false;
	PlanarVelocity = FVector2D::ZeroVector;
}

void AAtlantaDrivableVehicle::ServerRequestExit_Implementation()
{
	TryExit();
}

// ---------------------------------------------------------------------------------------------
// Input (local driver)
// ---------------------------------------------------------------------------------------------

void AAtlantaDrivableVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const APlayerController* DriverController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = DriverController ? DriverController->GetLocalPlayer() : nullptr;
	UAtlantaInputSubsystem* InputSubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UAtlantaInputSubsystem>() : nullptr;
	if (!EnhancedInput || !InputSubsystem)
	{
		UE_LOG(LogAtlantaGame, Error, TEXT("%s: Enhanced Input is not available, the car cannot be driven. Check Config/DefaultInput.ini."), *GetName());
		return;
	}

	InputSubsystem->ApplyDefaultMappings();

	// Same keys as on foot: W/S throttle and brake/reverse, A/D steer, Space handbrake, E get out.
	EnhancedInput->BindAction(InputSubsystem->GetMoveAction(), ETriggerEvent::Triggered, this, &AAtlantaDrivableVehicle::HandleDriveInput);
	EnhancedInput->BindAction(InputSubsystem->GetMoveAction(), ETriggerEvent::Completed, this, &AAtlantaDrivableVehicle::HandleDriveInputReleased);
	EnhancedInput->BindAction(InputSubsystem->GetLookAction(), ETriggerEvent::Triggered, this, &AAtlantaDrivableVehicle::HandleLookInput);
	EnhancedInput->BindAction(InputSubsystem->GetJumpAction(), ETriggerEvent::Started, this, &AAtlantaDrivableVehicle::HandleHandbrakePressed);
	EnhancedInput->BindAction(InputSubsystem->GetJumpAction(), ETriggerEvent::Completed, this, &AAtlantaDrivableVehicle::HandleHandbrakeReleased);
	EnhancedInput->BindAction(InputSubsystem->GetInteractAction(), ETriggerEvent::Started, this, &AAtlantaDrivableVehicle::HandleExitPressed);
}

bool AAtlantaDrivableVehicle::IsDriverMenuOpen() const
{
	const AAtlantaPlayerController* DriverController = Cast<AAtlantaPlayerController>(GetController());
	return DriverController && DriverController->IsMenuOpen();
}

void AAtlantaDrivableVehicle::HandleDriveInput(const FInputActionValue& Value)
{
	if (IsDriverMenuOpen())
	{
		DriveInput = FVector2D::ZeroVector;
		return;
	}

	const FVector2D Axis = Value.Get<FVector2D>();
	DriveInput = FVector2D(FMath::Clamp(Axis.X, -1.0, 1.0), FMath::Clamp(Axis.Y, -1.0, 1.0));
}

void AAtlantaDrivableVehicle::HandleDriveInputReleased(const FInputActionValue& Value)
{
	DriveInput = FVector2D::ZeroVector;
}

void AAtlantaDrivableVehicle::HandleLookInput(const FInputActionValue& Value)
{
	if (IsDriverMenuOpen())
	{
		return;
	}

	// Same as on foot, so mouse sensitivity and inversion match.
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
	SecondsSinceLook = 0.f;
}

void AAtlantaDrivableVehicle::HandleHandbrakePressed()
{
	bHandbrakeHeld = !IsDriverMenuOpen();
}

void AAtlantaDrivableVehicle::HandleHandbrakeReleased()
{
	bHandbrakeHeld = false;
}

void AAtlantaDrivableVehicle::HandleExitPressed()
{
	if (IsDriverMenuOpen())
	{
		return;
	}

	if (HasAuthority())
	{
		TryExit();
	}
	else
	{
		ServerRequestExit();
	}
}

void AAtlantaDrivableVehicle::ReleaseHeldInput()
{
	DriveInput = FVector2D::ZeroVector;
	bHandbrakeHeld = false;
}

// ---------------------------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------------------------

void AAtlantaDrivableVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocallyControlled())
	{
		Simulate(DeltaSeconds);
		UpdateCamera(DeltaSeconds);

		if (HasAuthority())
		{
			WriteNetState();
		}
		else
		{
			SecondsSinceMoveSent += DeltaSeconds;
			if (SecondsSinceMoveSent >= DriveMoveSendInterval)
			{
				SecondsSinceMoveSent = 0.f;
				ServerSubmitMove(GetActorLocation(), SimYaw, GetLocalForwardSpeed());
			}
		}
		return;
	}

	// The server moves a car with a remote driver only when that driver's poses arrive.
	if (!HasAuthority())
	{
		FollowNetState(DeltaSeconds);
	}
}

void AAtlantaDrivableVehicle::Simulate(float DeltaSeconds)
{
	// Long frames are cut short rather than letting the car tunnel through thin walls.
	const float Step = FMath::Min(DeltaSeconds, 0.05f);
	if (Step <= 0.f)
	{
		return;
	}

	const FVector2D Forward = DriveForward(SimYaw);
	const FVector2D Sideways(-Forward.Y, Forward.X);
	float ForwardSpeed = static_cast<float>(FVector2D::DotProduct(PlanarVelocity, Forward));
	float SideSpeed = static_cast<float>(FVector2D::DotProduct(PlanarVelocity, Sideways));
	const float Throttle = static_cast<float>(DriveInput.Y);
	const float SteerInput = static_cast<float>(DriveInput.X);

	if (Throttle > 0.05f)
	{
		if (ForwardSpeed < -10.f)
		{
			// Rolling backwards: W brakes first.
			ForwardSpeed = FMath::Min(ForwardSpeed + BrakeDeceleration * Throttle * Step, 0.f);
		}
		else
		{
			// Pull fades towards top speed, so the last km/h come slowly.
			const float Headroom = 1.f - FMath::Clamp(ForwardSpeed / MaxForwardSpeed, 0.f, 1.f);
			ForwardSpeed += Acceleration * Throttle * Step * (0.35f + 0.65f * Headroom);
		}
	}
	else if (Throttle < -0.05f)
	{
		if (ForwardSpeed > 10.f)
		{
			ForwardSpeed = FMath::Max(ForwardSpeed + BrakeDeceleration * Throttle * Step, 0.f);
		}
		else
		{
			ForwardSpeed += ReverseAcceleration * Throttle * Step;
		}
	}
	else
	{
		ForwardSpeed = FMath::FInterpConstantTo(ForwardSpeed, 0.f, Step, CoastDeceleration);
	}

	if (bHandbrakeHeld)
	{
		ForwardSpeed = FMath::FInterpConstantTo(ForwardSpeed, 0.f, Step, HandbrakeDeceleration);
	}
	ForwardSpeed = FMath::Clamp(ForwardSpeed, -MaxReverseSpeed, MaxForwardSpeed);

	// Tyres kill sideways speed; with the handbrake they mostly let go and the car slides.
	SideSpeed *= FMath::Exp(-(bHandbrakeHeld ? HandbrakeGrip : TyreGrip) * Step);

	// Bicycle model: less wheel lock at speed keeps the car stable on straights.
	const float SpeedRatio = FMath::Clamp(FMath::Abs(ForwardSpeed) / MaxForwardSpeed, 0.f, 1.f);
	const float MaxSteer = FMath::Lerp(MaxSteerAngleSlow, MaxSteerAngleFast, SpeedRatio);
	SteerAngle = FMath::FInterpTo(SteerAngle, SteerInput * MaxSteer, Step, 8.f);
	float YawRate = FMath::RadiansToDegrees(ForwardSpeed / Wheelbase * FMath::Tan(FMath::DegreesToRadians(SteerAngle)));
	if (bHandbrakeHeld)
	{
		YawRate *= 1.35f;
	}

	// Velocity stays in the old heading's frame; next step the turn shows up as sideways speed (slip).
	PlanarVelocity = Forward * ForwardSpeed + Sideways * SideSpeed;
	SimYaw = FRotator::NormalizeAxis(SimYaw + YawRate * Step);
	SetActorRotation(FRotator(0.f, SimYaw, 0.f));

	MoveBody(FVector(PlanarVelocity.X * Step, PlanarVelocity.Y * Step, 0.0));
	FollowGround(Step);
}

void AAtlantaDrivableVehicle::MoveBody(const FVector& Delta)
{
	if (Delta.IsNearlyZero())
	{
		return;
	}

	FHitResult Hit;
	AddActorWorldOffset(Delta, true, &Hit);
	if (!Hit.bBlockingHit)
	{
		return;
	}

	if (Hit.bStartPenetrating)
	{
		// Turning on the spot pushed a corner into something: step out of it.
		AddActorWorldOffset(Hit.Normal * (Hit.PenetrationDepth + 1.f), false);
		return;
	}

	const FVector2D WallNormal = FVector2D(Hit.Normal.X, Hit.Normal.Y).GetSafeNormal();
	if (WallNormal.IsNearlyZero())
	{
		return;
	}

	// Lose the speed going into the wall and a little of the rest, then slide along it.
	const double IntoWall = FVector2D::DotProduct(PlanarVelocity, WallNormal);
	if (IntoWall < 0.0)
	{
		PlanarVelocity -= WallNormal * IntoWall;
		PlanarVelocity *= 0.85;
	}

	const FVector Remaining = FVector::VectorPlaneProject(Delta * (1.f - Hit.Time), FVector(WallNormal, 0.0));
	if (!Remaining.IsNearlyZero())
	{
		AddActorWorldOffset(Remaining, true);
	}
}

void AAtlantaDrivableVehicle::FollowGround(float DeltaSeconds)
{
	const UWorld* World = GetWorld();
	const FVector Location = GetActorLocation();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AtlantaVehicleGround), false, this);
	if (Driver)
	{
		Params.AddIgnoredActor(Driver);
	}

	FHitResult GroundHit;
	const bool bOnGround = World->LineTraceSingleByObjectType(GroundHit, Location + FVector(0.f, 0.f, DriveHalfHeight + 60.f),
		Location - FVector(0.f, 0.f, 600.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params);

	if (bOnGround)
	{
		const double TargetZ = GroundHit.ImpactPoint.Z + DriveRideHeight;
		double NewZ = TargetZ;
		if (TargetZ >= Location.Z)
		{
			// Up a kerb: ease up instead of popping.
			NewZ = FMath::FInterpTo(Location.Z, TargetZ, static_cast<double>(DeltaSeconds), 18.0);
			VerticalSpeed = 0.f;
		}
		else
		{
			VerticalSpeed -= DriveGravity * DeltaSeconds;
			NewZ = FMath::Max(Location.Z + VerticalSpeed * DeltaSeconds, TargetZ);
			if (NewZ <= TargetZ + 0.5)
			{
				VerticalSpeed = 0.f;
			}
		}
		SetActorLocation(FVector(Location.X, Location.Y, NewZ));
		LastGroundedLocation = GetActorLocation();
		return;
	}

	VerticalSpeed -= DriveGravity * DeltaSeconds;
	SetActorLocation(Location + FVector(0.f, 0.f, VerticalSpeed * DeltaSeconds));
	if (GetActorLocation().Z < LastGroundedLocation.Z - DriveFallLimit)
	{
		SetActorLocation(LastGroundedLocation);
		PlanarVelocity = FVector2D::ZeroVector;
		VerticalSpeed = 0.f;
	}
}

void AAtlantaDrivableVehicle::SnapToGround()
{
	VerticalSpeed = 0.f;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(AtlantaVehicleSnap), false, this);
	FHitResult GroundHit;
	const FVector Location = GetActorLocation();
	if (GetWorld()->LineTraceSingleByObjectType(GroundHit, Location + FVector(0.f, 0.f, 500.f), Location - FVector(0.f, 0.f, 2000.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		SetActorLocation(FVector(Location.X, Location.Y, GroundHit.ImpactPoint.Z + DriveRideHeight));
	}
	LastGroundedLocation = GetActorLocation();
	LastAcceptedLocation = GetActorLocation();
	if (HasAuthority())
	{
		WriteNetState();
	}
}

void AAtlantaDrivableVehicle::UpdateCamera(float DeltaSeconds)
{
	APlayerController* DriverController = Cast<APlayerController>(GetController());
	if (!DriverController)
	{
		return;
	}

	// Once the mouse rests, swing the camera back behind the car (faster while moving).
	SecondsSinceLook += DeltaSeconds;
	if (SecondsSinceLook < 1.2f)
	{
		return;
	}
	const bool bMoving = FMath::Abs(GetLocalForwardSpeed()) > 150.f;
	const FRotator Behind(-12.f, SimYaw, 0.f);
	DriverController->SetControlRotation(FMath::RInterpTo(DriverController->GetControlRotation(), Behind, DeltaSeconds, bMoving ? 3.f : 1.2f));
}

void AAtlantaDrivableVehicle::WriteNetState()
{
	NetState.Location = GetActorLocation();
	NetState.Yaw = GetActorRotation().Yaw;
	NetState.Speed = IsLocallyControlled() ? GetLocalForwardSpeed() : 0.f;
}

// ---------------------------------------------------------------------------------------------
// Networking
// ---------------------------------------------------------------------------------------------

void AAtlantaDrivableVehicle::ServerSubmitMove_Implementation(FVector_NetQuantize10 InLocation, float InYaw, float InSpeed)
{
	if (!Driver)
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!FMath::IsFinite(InYaw) || !IsMoveAcceptable(InLocation, InSpeed))
	{
		// Rate-limited: until the driver applies the correction, its next poses fail as well.
		if (World->GetTimeSeconds() - LastCorrectionTime > 0.25)
		{
			LastCorrectionTime = World->GetTimeSeconds();
			ClientCorrectMove(GetActorLocation(), GetActorRotation().Yaw);
			UE_LOG(LogAtlantaGame, Verbose, TEXT("%s: corrected the driver's pose."), *GetName());
		}
		return;
	}

	const float NewYaw = FRotator::NormalizeAxis(InYaw);
	SetActorLocationAndRotation(InLocation, FRotator(0.f, NewYaw, 0.f));
	SimYaw = NewYaw;
	LastAcceptedLocation = InLocation;
	LastAcceptedMoveTime = World->GetTimeSeconds();

	NetState.Location = InLocation;
	NetState.Yaw = NewYaw;
	NetState.Speed = InSpeed;
}

bool AAtlantaDrivableVehicle::IsMoveAcceptable(const FVector& NewLocation, float NewSpeed) const
{
	if (NewLocation.ContainsNaN() || !FMath::IsFinite(NewSpeed))
	{
		return false;
	}
	if (NewSpeed > MaxForwardSpeed * 1.1f || NewSpeed < -MaxReverseSpeed * 1.1f)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	// Time since the last accepted pose, with slack for packets that arrive bunched together.
	const double Elapsed = FMath::Clamp(World->GetTimeSeconds() - LastAcceptedMoveTime, 0.0, 1.5);
	const double AllowedDistance = MaxForwardSpeed * 1.25 * Elapsed + 300.0;
	if (FVector::Dist2D(NewLocation, LastAcceptedLocation) > AllowedDistance)
	{
		return false;
	}
	if (FMath::Abs(NewLocation.Z - LastAcceptedLocation.Z) > 250.0 + DriveGravity * Elapsed)
	{
		return false;
	}

	// The body may not pass through walls between the two poses. A slightly smaller box, so
	// scraping along a wall is not mistaken for driving through it.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AtlantaVehicleValidate), false, this);
	if (Driver)
	{
		Params.AddIgnoredActor(Driver);
	}
	FHitResult WallHit;
	const bool bBlocked = World->SweepSingleByObjectType(WallHit, LastAcceptedLocation, NewLocation, GetActorQuat(),
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(Collision->GetUnscaledBoxExtent() * 0.8f), Params);
	if (!bBlocked || WallHit.bStartPenetrating)
	{
		return true;
	}
	return FVector::Dist(WallHit.Location, NewLocation) < 60.0;
}

void AAtlantaDrivableVehicle::ClientCorrectMove_Implementation(FVector_NetQuantize10 InLocation, float InYaw)
{
	SimYaw = FRotator::NormalizeAxis(InYaw);
	SetActorLocationAndRotation(InLocation, FRotator(0.f, SimYaw, 0.f));
	PlanarVelocity = FVector2D::ZeroVector;
	VerticalSpeed = 0.f;
	LastGroundedLocation = InLocation;
}

void AAtlantaDrivableVehicle::FollowNetState(float DeltaSeconds)
{
	const FVector Target = NetState.Location;
	const FRotator TargetRotation(0.f, NetState.Yaw, 0.f);
	const FVector Current = GetActorLocation();
	if (FVector::DistSquared(Current, Target) > FMath::Square(DriveSnapDistance))
	{
		SetActorLocationAndRotation(Target, TargetRotation);
		return;
	}
	if (FVector::DistSquared(Current, Target) < 0.01 && FMath::IsNearlyEqual(static_cast<float>(GetActorRotation().Yaw), NetState.Yaw, 0.05f))
	{
		return;
	}

	SetActorLocationAndRotation(FMath::VInterpTo(Current, Target, DeltaSeconds, 12.f),
		FMath::RInterpTo(GetActorRotation(), TargetRotation, DeltaSeconds, 12.f));
}

// ---------------------------------------------------------------------------------------------
// Body
// ---------------------------------------------------------------------------------------------

void AAtlantaDrivableVehicle::BuildBody()
{
	if (bBodyBuilt)
	{
		return;
	}
	bBodyBuilt = true;

	// A dedicated server never draws the car.
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	using S = EAtlantaSurface;
	constexpr int32 PaintCount = static_cast<int32>(UE_ARRAY_COUNT(DrivePaints));
	const EAtlantaSurface Paint = DrivePaints[Style % PaintCount];

	// Sizes in cm, heights measured from the road.
	constexpr float BodyLength = 450.f;
	constexpr float BodyWidth = 184.f;
	constexpr float BodyBottom = 20.f;
	constexpr float BodyTop = 76.f;
	constexpr float CabinLength = 240.f;
	constexpr float CabinWidth = 168.f;
	constexpr float CabinX = -25.f;
	constexpr float CabinTop = 128.f;
	constexpr float WheelX = 145.f;
	constexpr float WheelY = 86.f;
	constexpr float WheelRadius = 34.f;
	constexpr float HalfBody = BodyLength * 0.5f;

	DriveAddPart(this, CubeMesh, Paint, FVector(0.f, 0.f, (BodyBottom + BodyTop) * 0.5f), FVector(BodyLength, BodyWidth, BodyTop - BodyBottom));
	DriveAddPart(this, CubeMesh, S::CarGlass, FVector(CabinX, 0.f, (BodyTop + CabinTop) * 0.5f), FVector(CabinLength, CabinWidth, CabinTop - BodyTop));
	DriveAddPart(this, CubeMesh, Paint, FVector(CabinX - 5.f, 0.f, CabinTop + 3.f), FVector(CabinLength - 26.f, CabinWidth - 6.f, 6.f));
	DriveAddPart(this, CubeMesh, S::MetalDark, FVector(HalfBody + 2.f, 0.f, 32.f), FVector(8.f, BodyWidth, 16.f));
	DriveAddPart(this, CubeMesh, S::MetalDark, FVector(-HalfBody - 2.f, 0.f, 32.f), FVector(8.f, BodyWidth, 16.f));

	const float Sides[] = { -1.f, 1.f };
	for (const float Side : Sides)
	{
		DriveAddPart(this, CubeMesh, S::Headlight, FVector(HalfBody + 1.f, Side * (BodyWidth * 0.5f - 30.f), BodyTop - 14.f), FVector(6.f, 34.f, 14.f));
		DriveAddPart(this, CubeMesh, S::Taillight, FVector(-HalfBody - 1.f, Side * (BodyWidth * 0.5f - 28.f), BodyTop - 12.f), FVector(6.f, 30.f, 12.f));
		for (const float End : Sides)
		{
			// Cylinder axis turned from Z to Y.
			DriveAddPart(this, CylinderMesh, S::Tire, FVector(End * WheelX, Side * WheelY, WheelRadius),
				FVector(WheelRadius * 2.f, WheelRadius * 2.f, 24.f), FRotator(0.f, 0.f, 90.f));
		}
	}
}

#undef LOCTEXT_NAMESPACE

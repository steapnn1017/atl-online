#include "AtlantaCriminalContractPoint.h"

#include "AtlantaEconomyLog.h"
#include "AtlantaEconomyPlayerState.h"
#include "AtlantaInteractableComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AtlantaCriminalContractPoint"

AAtlantaCriminalContractPoint::AAtlantaCriminalContractPoint()
{
	bReplicates = true;
	SetReplicateMovement(false);
	SetNetCullDistanceSquared(FMath::Square(40000.f));
	SetCanBeDamaged(false);

	Interactable = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("ContractInteraction"));
	SetRootComponent(Interactable);

	DisplayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ContractDisplay"));
	DisplayMesh->SetupAttachment(Interactable);
	DisplayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisplayMesh->SetRelativeLocation(FVector(0.f, 0.f, 42.f));
	DisplayMesh->SetRelativeScale3D(FVector(0.55f, 0.18f, 0.38f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ContractCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (ContractCube.Succeeded())
	{
		DisplayMesh->SetStaticMesh(ContractCube.Object);
	}

	DisplayText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ContractLabel"));
	DisplayText->SetupAttachment(Interactable);
	DisplayText->SetRelativeLocation(FVector(0.f, 0.f, 105.f));
	DisplayText->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	DisplayText->SetHorizontalAlignment(EHTA_Center);
	DisplayText->SetVerticalAlignment(EVRTA_TextCenter);
	DisplayText->SetWorldSize(18.f);
	DisplayText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AAtlantaCriminalContractPoint::ConfigureContract(FName InContractId, FName InContrabandItemId,
	const FText& InDisplayName, int32 InRequiredReputation, int64 InCashReward, int32 InReputationReward,
	uint8 InWantedLevel, bool bInDropOffPoint)
{
	if (!HasAuthority() || InContractId.IsNone() || InContrabandItemId.IsNone() || InDisplayName.IsEmpty() ||
		InRequiredReputation < 0 || InCashReward <= 0 || InReputationReward <= 0 || InWantedLevel > 5)
	{
		return;
	}
	ContractId = InContractId;
	ContrabandItemId = InContrabandItemId;
	DisplayName = InDisplayName;
	RequiredReputation = InRequiredReputation;
	CashReward = InCashReward;
	ReputationReward = InReputationReward;
	WantedLevel = InWantedLevel;
	bDropOffPoint = bInDropOffPoint;
	RefreshPresentation();
	ForceNetUpdate();
}

void AAtlantaCriminalContractPoint::BeginPlay()
{
	Super::BeginPlay();
	RefreshPresentation();
	if (HasAuthority() && Interactable)
	{
		Interactable->OnInteracted.AddDynamic(this, &AAtlantaCriminalContractPoint::HandleInteracted);
	}
}

void AAtlantaCriminalContractPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, ContractId);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, ContrabandItemId);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, DisplayName);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, RequiredReputation);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, CashReward);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, ReputationReward);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, WantedLevel);
	DOREPLIFETIME(AAtlantaCriminalContractPoint, bDropOffPoint);
}

void AAtlantaCriminalContractPoint::HandleInteracted(UAtlantaInteractableComponent*, APawn* InstigatorPawn)
{
	if (!HasAuthority() || !IsValid(InstigatorPawn) || ContractId.IsNone() || ContrabandItemId.IsNone())
	{
		return;
	}

	AAtlantaEconomyPlayerState* EconomyState = Cast<AAtlantaEconomyPlayerState>(InstigatorPawn->GetPlayerState());
	if (!EconomyState || !EconomyState->IsEconomyReady())
	{
		return;
	}

	const bool bSucceeded = bDropOffPoint
		? EconomyState->CompleteCriminalContract(ContractId, ContrabandItemId, CashReward, ReputationReward, WantedLevel)
		: EconomyState->AcceptCriminalContract(ContractId, ContrabandItemId, RequiredReputation);
	if (!bSucceeded)
	{
		UE_LOG(LogAtlantaEconomy, Verbose, TEXT("Contract interaction rejected: contract=%s player=%s dropoff=%s"),
			*ContractId.ToString(), *EconomyState->GetPlayerName(), bDropOffPoint ? TEXT("true") : TEXT("false"));
		return;
	}
	UE_LOG(LogAtlantaEconomy, Log, TEXT("Contract %s: contract=%s player=%s"),
		bDropOffPoint ? TEXT("completed") : TEXT("accepted"), *ContractId.ToString(), *EconomyState->GetPlayerName());
}

void AAtlantaCriminalContractPoint::OnRep_ContractConfiguration()
{
	RefreshPresentation();
}

void AAtlantaCriminalContractPoint::RefreshPresentation()
{
	if (!Interactable || !DisplayText)
	{
		return;
	}
	if (bDropOffPoint)
	{
		DisplayText->SetText(LOCTEXT("DropoffLabel", "COURIER HANDOFF"));
		Interactable->SetPromptText(FText::Format(LOCTEXT("DropoffPrompt", "Deliver {0}"), DisplayName));
	}
	else
	{
		DisplayText->SetText(LOCTEXT("PickupLabel", "UNMARKED PICKUP"));
		Interactable->SetPromptText(FText::Format(LOCTEXT("AcceptPrompt", "Accept {0} — ${1}"),
			DisplayName, FText::AsNumber(CashReward)));
	}
}

#undef LOCTEXT_NAMESPACE

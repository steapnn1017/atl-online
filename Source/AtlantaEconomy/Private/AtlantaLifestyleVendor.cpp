#include "AtlantaLifestyleVendor.h"

#include "AtlantaEconomyLog.h"
#include "AtlantaInteractableComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AtlantaLifestyleVendor"

FAtlantaVehicleDeliveryRequested AAtlantaLifestyleVendor::OnVehicleDeliveryRequested;

AAtlantaLifestyleVendor::AAtlantaLifestyleVendor()
{
	bReplicates = true;
	SetCanBeDamaged(false);

	Interactable = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("PurchaseInteraction"));
	SetRootComponent(Interactable);

	DisplayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VendorDisplay"));
	DisplayMesh->SetupAttachment(Interactable);
	DisplayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisplayMesh->SetRelativeLocation(FVector(0.f, 0.f, 42.f));
	DisplayMesh->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.42f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> VendorCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (VendorCube.Succeeded())
	{
		DisplayMesh->SetStaticMesh(VendorCube.Object);
	}

	DisplayText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("VendorLabel"));
	DisplayText->SetupAttachment(Interactable);
	DisplayText->SetRelativeLocation(FVector(0.f, 0.f, 115.f));
	DisplayText->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	DisplayText->SetHorizontalAlignment(EHTA_Center);
	DisplayText->SetVerticalAlignment(EVRTA_TextCenter);
	DisplayText->SetWorldSize(24.f);
	DisplayText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AAtlantaLifestyleVendor::ConfigureOffer(EAtlantaLifestyleCategory Category, FName ItemId, const FText& DisplayName, int64 Price)
{
	if (!HasAuthority())
	{
		return;
	}
	OfferCategory = Category;
	OfferItemId = ItemId;
	OfferDisplayName = DisplayName;
	OfferPrice = Price;
	RefreshOffer();
}

void AAtlantaLifestyleVendor::BeginPlay()
{
	Super::BeginPlay();
	RefreshOffer();
	if (HasAuthority())
	{
		Interactable->OnInteracted.AddDynamic(this, &AAtlantaLifestyleVendor::HandleInteracted);
	}
}

void AAtlantaLifestyleVendor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAtlantaLifestyleVendor, OfferCategory);
	DOREPLIFETIME(AAtlantaLifestyleVendor, OfferItemId);
	DOREPLIFETIME(AAtlantaLifestyleVendor, OfferDisplayName);
	DOREPLIFETIME(AAtlantaLifestyleVendor, OfferPrice);
}

void AAtlantaLifestyleVendor::HandleInteracted(UAtlantaInteractableComponent*, APawn* InstigatorPawn)
{
	if (!HasAuthority() || !IsValid(InstigatorPawn) || OfferItemId.IsNone() || OfferPrice <= 0)
	{
		return;
	}

	AAtlantaEconomyPlayerState* EconomyState = Cast<AAtlantaEconomyPlayerState>(InstigatorPawn->GetPlayerState());
	if (!EconomyState)
	{
		return;
	}

	// Owners collect their vehicle again for free; everyone else pays the server price.
	const bool bVehicleOffer = OfferCategory == EAtlantaLifestyleCategory::Vehicle;
	const bool bCollectOwnedVehicle = bVehicleOffer && EconomyState->IsEconomyReady() && EconomyState->GetOwnedVehicleIds().Contains(OfferItemId);
	if (!bCollectOwnedVehicle && !EconomyState->PurchaseLifestyleItem(OfferCategory, OfferItemId, OfferPrice))
	{
		UE_LOG(LogAtlantaEconomy, Verbose, TEXT("Lifestyle purchase rejected: item=%s player=%s"), *OfferItemId.ToString(), *EconomyState->GetPlayerName());
		return;
	}

	if (bVehicleOffer)
	{
		OnVehicleDeliveryRequested.Broadcast(InstigatorPawn, OfferItemId, OfferDisplayName);
	}
}

void AAtlantaLifestyleVendor::OnRep_Offer()
{
	RefreshOffer();
}

void AAtlantaLifestyleVendor::RefreshOffer()
{
	if (!Interactable || !DisplayText)
	{
		return;
	}

	FText CategoryLabel;
	switch (OfferCategory)
	{
	case EAtlantaLifestyleCategory::Vehicle:
		CategoryLabel = LOCTEXT("VehicleOffer", "VEHICLE");
		break;
	case EAtlantaLifestyleCategory::Property:
		CategoryLabel = LOCTEXT("PropertyOffer", "PROPERTY");
		break;
	case EAtlantaLifestyleCategory::Clothing:
		CategoryLabel = LOCTEXT("ClothingOffer", "CLOTHING");
		break;
	default:
		CategoryLabel = LOCTEXT("OtherOffer", "FOR SALE");
		break;
	}

	DisplayText->SetText(FText::Format(LOCTEXT("VendorSign", "{0}\n${1}"), CategoryLabel, FText::AsNumber(OfferPrice)));
	// One prompt for everyone (it is not per player): vehicle owners get theirs delivered instead of paying again.
	const FText Prompt = OfferCategory == EAtlantaLifestyleCategory::Vehicle
		? FText::Format(LOCTEXT("BuyVehicleOffer", "Buy {0} — ${1} (owners: collect)"), OfferDisplayName, FText::AsNumber(OfferPrice))
		: FText::Format(LOCTEXT("BuyOffer", "Buy {0} — ${1}"), OfferDisplayName, FText::AsNumber(OfferPrice));
	Interactable->SetPromptText(Prompt);
}

#undef LOCTEXT_NAMESPACE

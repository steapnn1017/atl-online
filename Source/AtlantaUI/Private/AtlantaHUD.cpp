#include "AtlantaHUD.h"

#include "AtlantaPlayerController.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SAtlantaHUDOverlay.h"
#include "Widgets/SAtlantaMenu.h"

void AAtlantaHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* OwningController = GetOwningPlayerController();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	ULocalPlayer* LocalPlayer = OwningController ? OwningController->GetLocalPlayer() : nullptr;
	if (!LocalPlayer || !Viewport)
	{
		return;
	}

	AAtlantaPlayerController* AtlantaController = Cast<AAtlantaPlayerController>(OwningController);

	Overlay = SNew(SAtlantaHUDOverlay).OwningPlayer(OwningController);
	Viewport->AddViewportWidgetForPlayer(LocalPlayer, Overlay.ToSharedRef(), 10);

	if (AtlantaController)
	{
		Menu = SNew(SAtlantaMenu).OwningPlayer(AtlantaController);
		Menu->SetVisibility(EVisibility::Collapsed);
		Viewport->AddViewportWidgetForPlayer(LocalPlayer, Menu.ToSharedRef(), 20);

		MenuController = AtlantaController;
		MenuStateHandle = AtlantaController->OnMenuStateChanged.AddUObject(this, &AAtlantaHUD::HandleMenuStateChanged);
	}
}

void AAtlantaHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AAtlantaPlayerController* AtlantaController = MenuController.Get())
	{
		AtlantaController->OnMenuStateChanged.Remove(MenuStateHandle);
	}

	const APlayerController* OwningController = GetOwningPlayerController();
	ULocalPlayer* LocalPlayer = OwningController ? OwningController->GetLocalPlayer() : nullptr;
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (LocalPlayer && Viewport)
	{
		if (Overlay)
		{
			Viewport->RemoveViewportWidgetForPlayer(LocalPlayer, Overlay.ToSharedRef());
		}
		if (Menu)
		{
			Viewport->RemoveViewportWidgetForPlayer(LocalPlayer, Menu.ToSharedRef());
		}
	}
	Overlay.Reset();
	Menu.Reset();

	Super::EndPlay(EndPlayReason);
}

void AAtlantaHUD::HandleMenuStateChanged(bool bOpen)
{
	if (!Menu)
	{
		return;
	}

	// Shown and hidden without animation: it is opened from the keyboard, often.
	Menu->SetVisibility(bOpen ? EVisibility::Visible : EVisibility::Collapsed);
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	if (bOpen)
	{
		// Focus the first button so gamepad and keyboard navigation work immediately.
		FSlateApplication::Get().SetKeyboardFocus(Menu->GetInitialFocus(), EFocusCause::SetDirectly);
	}
	else
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

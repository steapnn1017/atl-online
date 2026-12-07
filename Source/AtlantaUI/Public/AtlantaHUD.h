#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AtlantaHUD.generated.h"

class AAtlantaPlayerController;
class SAtlantaHUDOverlay;
class SAtlantaMenu;

/**
 * Puts the Slate HUD and the in-game menu on the owning player's part of the screen.
 *
 * Only exists on machines with a local player. It reads game state and sends menu choices back
 * to the player controller; it never changes gameplay state itself.
 */
UCLASS()
class ATLANTAUI_API AAtlantaHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleMenuStateChanged(bool bOpen);

	TSharedPtr<SAtlantaHUDOverlay> Overlay;
	TSharedPtr<SAtlantaMenu> Menu;

	TWeakObjectPtr<AAtlantaPlayerController> MenuController;
	FDelegateHandle MenuStateHandle;
};

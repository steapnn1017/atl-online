#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "AtlantaPlayerController.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FAtlantaMenuStateChanged, bool /*bOpen*/);

/**
 * Local input setup and the in-game menu.
 *
 * The menu does not pause the world, since other players keep playing. It frees the mouse and the
 * character ignores movement and action input until it closes. The HUD draws the menu and
 * listens to OnMenuStateChanged.
 */
UCLASS()
class ATLANTAGAME_API AAtlantaPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	bool IsMenuOpen() const { return bMenuOpen; }
	void SetMenuOpen(bool bOpen);
	void ToggleMenu();
	void QuitToDesktop();

	FAtlantaMenuStateChanged OnMenuStateChanged;

	/**
	 * Development builds only: damages your own character so death and respawn can be tested.
	 * Console: AtlantaHurtSelf 40
	 */
	UFUNCTION(Exec)
	void AtlantaHurtSelf(float Amount = 25.f);

	/**
	 * Development builds only: sets the time of day for everyone, e.g. AtlantaSetTime 21.5.
	 * The server accepts it only where the game mode allows cheats (standalone and the editor),
	 * so a client cannot change the time on a dedicated server.
	 */
	UFUNCTION(Exec)
	void AtlantaSetTime(float Hours = 12.f);

protected:
	virtual void SetupInputComponent() override;

	/** A player who leaves while driving: the car stays parked and the hidden character is removed. */
	virtual void PawnLeavingGame() override;

private:
	UFUNCTION(Server, Reliable)
	void ServerHurtSelf(float Amount);

	UFUNCTION(Server, Reliable)
	void ServerSetTime(float Hours);

	bool bMenuOpen = false;
};

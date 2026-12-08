# Development guide

How to work on Project Atlanta day to day. To get a working build first, see [BUILD.md](BUILD.md).
For how the pieces fit together, see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Daily loop

1. `git pull` (LFS objects come with it once `git lfs install` has run).
2. Close the editor and compile from Visual Studio or with `.\Tools\build-windows.ps1 -CompileOnly`.
   Prefer this to Live Coding whenever a header, a `UPROPERTY` or a `UFUNCTION` changed.
3. Open the editor and press Play. Press P for the menu (Esc stops PIE).
4. Before pushing, run `python Tools/validate_repo.py` (this is CI's validate job) and compile once more.

## Where things live

| I want to change… | Look in |
| --- | --- |
| Walk, run, sprint or crouch speeds, jump, rotation rate | `UAtlantaCharacterMovementComponent` constructor (`AtlantaGame/Private/Character/`) |
| Camera distance, lag, FOV | `AAtlantaCharacter` constructor |
| Health, fall damage thresholds | `UAtlantaHealthComponent`, `AAtlantaCharacter::Landed` |
| Respawn delay, corpse lifetime | `AAtlantaGameMode` (`RespawnDelay`, `CorpseLifeSpan`) |
| Key bindings, look sensitivity, dead zones | `UAtlantaInputSubsystem::BuildDefaultMappings` |
| Character mesh and animation paths, HUD class | *Project Settings → Game → Atlanta Game* (`UAtlantaGameSettings`) |
| Which maps get the generated city, surface material, sun angle | *Project Settings → Game → Atlanta City* (`UAtlantaCitySettings`) |
| Street names, block plan, what stands on each parcel, spawn points | `FAtlantaCityLayout::MakeDowntown` (`AtlantaWorld/Private/AtlantaCityLayout.cpp`) |
| Colours and roughness of every surface | `BuildLookTable` in `AtlantaSurfaces.cpp` |
| Building shapes | `AtlantaWorld/Private/Builders/` (one file per family: streets, buildings, store) |
| Doors | `AAtlantaDoor` |
| HUD layout and colours | `AtlantaUI/Private/Widgets/`, palette in `AtlantaHUDStyle.h` |
| Server-priced lifestyle offers and owned item IDs | `AAtlantaLifestyleVendor`, `AAtlantaEconomyPlayerState` (`AtlantaEconomy`) |
| Profile persistence transport | `UAtlantaBackendSubsystem` (server only), ASP.NET service in `Services/AtlantaBackend/` |

Project settings classes keep their defaults in C++ constructors. Put a value in
`Config/DefaultGame.ini` only when it must differ from the default.

## Adding an interactable

Every interaction goes through the same path: the client picks a target, the server validates
range, line of sight, enabled state and rate, then `OnInteracted` fires **on the server only**.
Make state changes there and replicate the result.

```cpp
// MyVendingMachine.h
UCLASS()
class ATLANTAWORLD_API AMyVendingMachine : public AActor
{
	GENERATED_BODY()

public:
	AMyVendingMachine();

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleInteracted(UAtlantaInteractableComponent* Interactable, APawn* InstigatorPawn);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAtlantaInteractableComponent> InteractPoint;
};

// MyVendingMachine.cpp
AMyVendingMachine::AMyVendingMachine()
{
	bReplicates = true;
	InteractPoint = CreateDefaultSubobject<UAtlantaInteractableComponent>(TEXT("InteractPoint"));
	SetRootComponent(InteractPoint);
}

void AMyVendingMachine::BeginPlay()
{
	Super::BeginPlay();
	// The prompt is local text: set it on every machine.
	InteractPoint->SetPromptText(NSLOCTEXT("Atlanta", "VendingPrompt", "Buy a drink"));
	if (HasAuthority())
	{
		InteractPoint->OnInteracted.AddDynamic(this, &AMyVendingMachine::HandleInteracted);
	}
}

void AMyVendingMachine::HandleInteracted(UAtlantaInteractableComponent* Interactable, APawn* InstigatorPawn)
{
	// Server. Change replicated state here; never trust anything else sent by the client.
}
```

The HUD prompt and the key cap appear automatically, because the HUD reads the player's focused interactable.

## Changing the city

The district is plain data (`FAtlantaCityLayout`) that the builders turn into geometry. The
minimap and the street names on the HUD read the same data, so they never disagree with the world.

- To change what stands on a block, edit its parcels in `MakeDowntown`.
- To add a building family, add an `EAtlantaBuildingKind` value, a builder function in
  `Builders/`, and a case in `FAtlantaCityBuilder`.
- Generation is deterministic. Each builder seeds its `FRandomStream` from `Layout.Seed`, so
  the server and every client produce identical geometry. Never use `FMath::Rand` in a builder.
- Gameplay actors (doors) spawn only when the builder runs with authority. Clients receive them
  through replication. Visual-only pieces are built everywhere except on a dedicated server.

## Networking rules

- The server decides. Clients send intentions (RPCs) and receive state (replicated properties).
- Validate every server RPC parameter: finite, in range, and owned by the caller.
- Movement modes that change speed go through the movement component's saved-move flags,
  never through `MaxWalkSpeed` set from input. See `UAtlantaCharacterMovementComponent`.
- Mark anything a client must not do with `HasAuthority()` checks or `BlueprintAuthorityOnly`.

### Testing networked code

In the editor: *Play → Net Mode: Play As Listen Server*, *Number of Players: 2*. Also test with a
dedicated server (see BUILD.md), because listen-server hosts hide many replication bugs. Use
`Net PktLag=150` and `Net PktLoss=2` in the client console to test under latency and packet loss.

**Phase 1 networking has not been tested yet.** The first person who runs these tests should
record the results in [docs/ROADMAP.md](docs/ROADMAP.md).

## Logging

| Category | Module |
| --- | --- |
| `LogAtlantaGame` | Character, game mode, input, player controller |
| `LogAtlantaWorld` | City generation, doors, materials |
| `LogAtlantaInteraction` | Interaction requests. Rejections log at `Verbose`: `Log LogAtlantaInteraction Verbose` |

## Manual test checklist (until automated tests exist)

- [ ] The game starts in the editor and standalone, and the city appears, with no errors in the log
- [ ] Walk, run, sprint, crouch and jump. The HUD gait chip matches the movement
- [ ] Street name and district update when crossing streets. The minimap arrow follows the camera yaw
- [ ] Doors: the prompt appears when facing one in range, E opens it away from you, and it closes on its own after about 6 s
- [ ] `AtlantaHurtSelf 30` lowers health and the trail catches up. Below 30% the bar turns red
- [ ] `AtlantaHurtSelf 200`: the death notice and countdown appear, then you respawn after 5 s
- [ ] Lifestyle kiosks: each prompt shows the configured item and price; enough cash purchases it once, insufficient cash and duplicate purchases leave the balance unchanged
- [ ] Two-player lifestyle test: purchase records are owner-only; a second client cannot change an offer price or claim another player's purchase
- [ ] With local PostgreSQL/API and a trusted online ID, join loads the server profile before economy actions; verify first-create, reconnect, periodic save, logout and stale-write conflict
- [ ] Backend outage / invalid token: no profile is overwritten and economy actions remain blocked until a valid load/save succeeds
- [ ] Phase 6 courier contract: pickup adds exactly one `sealed_crate`; only the matching drop-off consumes it and awards the configured server reward once
- [ ] Contract abuse checks: no active-contract stacking, wrong-contract drop-off, repeated completion, or cooldown bypass after reconnect
- [ ] Contract persistence: reconnect restores active contract/item and last-completion cooldown; malformed profile is rejected without partial inventory mutation
- [ ] A fall from a parking deck roof damages you
- [ ] The menu opens and closes with P or Start. Resume and *Quit to desktop* work. Movement is ignored while it is open
- [ ] Gamepad: every action in the controls table works
- [ ] Two players (listen server and dedicated): all of the above, from both sides

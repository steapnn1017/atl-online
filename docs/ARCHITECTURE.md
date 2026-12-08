# Architecture

This document records the Phase 1 decisions and why they were made. Update it whenever one changes.

## Modules

```
AtlantaInteraction      interactor / interactable components, Interaction trace channel
        ▲
AtlantaWorld            city layout data, runtime generation, doors, sky rig, city settings
        ▲
AtlantaGame             game mode, player controller, character, movement, health, input, game settings
        ▲
AtlantaUI               AAtlantaHUD, Slate overlay, minimap, pause menu
AtlantaEconomy          player finances, inventory, wanted state, ownership and purchases
AtlantaAmbient          traffic and pedestrian actors

Dedicated game server ── HTTPS + server token ──> AtlantaBackend (.NET 10) ──> PostgreSQL
```

| Module | Engine dependencies | Why |
| --- | --- | --- |
| AtlantaInteraction | Core, CoreUObject, Engine, PhysicsCore (private) | Overlap and line-of-sight queries |
| AtlantaWorld | + DeveloperSettings | `UAtlantaCitySettings` in Project Settings |
| AtlantaGame | + InputCore, EnhancedInput, DeveloperSettings, SlateCore (private) | Input, `UAtlantaGameSettings`, the UI input mode for the menu |
| AtlantaUI | + Slate, SlateCore, InputCore (private) | Widgets |
| AtlantaEconomy | + AtlantaInteraction | Server validated transactions and interactables |
| AtlantaAmbient | Core engine modules | Traffic and pedestrian simulation actors |

Arrows point from user to dependency. **AtlantaGame does not depend on AtlantaUI.** The game
mode loads the HUD class from `UAtlantaGameSettings::HUDClass` by path, so the UI can be
replaced (for example by UMG in Phase 7) without touching gameplay code, and the dedicated server
never needs UI code.

Targets: `ProjectAtlanta` (Game), `ProjectAtlantaEditor`, `ProjectAtlantaServer` (dedicated server, needs an engine built from source).

### External dependencies

Phase 1 uses only engine modules and two engine plugins:

- **EnhancedInput**: UE5's standard input system. The legacy input system is deprecated.
- **PythonScriptPlugin** (editor only): runs `Tools/Setup/*.py`, which creates assets reproducibly instead of committing hand-made binaries.

Phase 5 adds ASP.NET Core 10 and PostgreSQL through one direct Npgsql 10 package in
`Services/AtlantaBackend`. ASP.NET Core is the single private API boundary; Unreal clients never
connect to the database. Npgsql is used directly for the small profile repository so the service
does not add an ORM or an extra service. The self-hosted Windows game server sends a server-owned
profile snapshot with a secret read only from its process environment. Secrets never enter the
project config or the game client.

EOS is not enabled or configured in the project yet. Once the EOS Product User ID is available from
the active Unreal Online Subsystem, it becomes the account key. That login path still requires the
Epic Developer Portal product/client setup and a Windows runtime test.

## Runtime flow

```
Engine boots → /Engine/Maps/Entry (empty map, listed in UAtlantaCitySettings::GeneratedCityMaps)
  Server:  AAtlantaGameMode::InitGame
             └─ UAtlantaCitySubsystem::EnsureCityBuilt
                  ├─ FAtlantaCityLayout::MakeDowntown()      plain data: streets, blocks, parcels, spawns
                  ├─ spawn AAtlantaCityActor "AtlantaCity"    one actor, instanced static meshes per mesh+surface
                  ├─ FAtlantaCityBuilder::Build()             streets, buildings, store, doors (authority only)
                  ├─ APlayerStart at every spawn point        (authority only)
                  └─ AAtlantaSkyRig                           sun, sky atmosphere, sky light, height fog, post process (not on dedicated server)
  Client:  UAtlantaCitySubsystem::OnWorldBeginPlay → the same EnsureCityBuilt, without gameplay actors
Player joins → AAtlantaPlayerController → AAtlantaCharacter at a PlayerStart
Local player → UAtlantaInputSubsystem builds input actions and mappings at runtime
             → AAtlantaHUD adds SAtlantaHUDOverlay and SAtlantaMenu to the viewport
Server PostLogin → UAtlantaBackendSubsystem loads profile using the Online Subsystem ID
                 → AAtlantaEconomyPlayerState applies validated state before economy actions
                 → every 60 s / Logout: server posts a revision-checked snapshot
                 → AtlantaBackend validates bearer token + bounded payload → PostgreSQL
```

### Why generate the city at runtime

- **No binary map to merge.** The whole district is reviewable C++ and data. Two people can change it in one week without LFS lock conflicts.
- **Determinism replaces replication.** Every machine builds identical geometry from the same
  layout and seed, so none of it is replicated. Only gameplay actors (doors) replicate. The city
  actor and its components have fixed names and are flagged as net-addressable, so a character
  standing on them can use them as a movement base over the network.
- **Fast iteration.** A full district builds in milliseconds (logged at startup).

The trade-off is that artists cannot place or tweak things in the editor. Phase 2 moves to
authored maps with World Partition for the larger city. The layout data and the builders can then
generate the initial blockout into a real map, or remain for procedural fill. See the risks in [ROADMAP.md](ROADMAP.md).

### Rendering

One parent material (`M_AtlantaSurface`, made by `Tools/Setup/create_surface_material.py`)
with Color, Roughness, Metallic and Emissive parameters. `AtlantaSurfaces` holds a table of
named looks (asphalt, brick, glass…) and creates one dynamic instance per look. Geometry is
engine basic shapes drawn with instanced static meshes: one component per combination of shape, look and collision type.
Lumen, virtual shadow maps and TSR are enabled in `DefaultEngine.ini`. The scalability settings
are the engine defaults. Project-specific graphics settings are Phase 7 work.

## Networking model

Server-authoritative. Clients send intentions and the server owns every gameplay decision.

| System | Authority | Replicated as | Client role |
| --- | --- | --- | --- |
| Movement, gait (walk, run, sprint, crouch) | Server, with client prediction | `UCharacterMovementComponent` saved moves. Sprint and walk ride in `FLAG_Custom_0` and `FLAG_Custom_1` | Predicts locally, corrected by the server |
| Health | Server (`ApplyDamage` is authority-only) | `Health` with RepNotify | Displays it |
| Fall damage | Server, in `Landed` | Through health | Nothing |
| Death and respawn | Game mode | `RespawnTime` (server world time) on the character | Countdown on the HUD |
| Interaction | Server validates enabled state, range plus tolerance, line of sight and a rate limit | Result state of the target (a door's `OpenState`) | Picks a focus, sends `ServerInteract` |
| Doors | Server | `OpenState` (−1, 0, +1) and `Style` | Animates the swing locally |
| Menu | Local only | Nothing | Does not pause the world, because the game is online |
| `AtlantaHurtSelf` cheat | Server RPC, validated, not in Shipping | Through health | Console command |
| Persistent profile load/save | Game server only, via private HTTPS API and process secret | Revisioned profile snapshot in PostgreSQL | No direct API or database access |
| Criminal delivery contract | Server spawned pickup/drop-off actors; PlayerState validates item, cooldown and rewards | Active contract and completion UTC persisted with profile | Client only sends an interaction intent |

Profile loads lock economy mutations until a valid profile is applied. If a persistence write fails,
the server pauses new economy mutations and retries the same revision; a conflict cannot overwrite a
newer snapshot. In sessions without a configured backend or online account ID, the game runs in
explicitly session-only mode. This is not a substitute for EOS authentication or a tested deployment.

Phase 6 contract pairs are configured in Atlanta City project settings. The starter entry uses a
fictional `sealed_crate` inventory item. Pickup sets the active contract and adds the item; the
matching drop-off consumes it and awards the configured server values. Completion stores a
five-minute per-player cooldown in the profile.
Only one active contract is supported in this slice. New contract catalogs, business ownership and
police response remain separate work; a client cannot report a reward or choose an item ID.

## Character

`AAtlantaCharacter` is a thin composition of components:

- `UAtlantaCharacterMovementComponent` decides speeds per gait: walk 180, run 420, sprint 680, crouch 200 (cm/s).
- `UAtlantaHealthComponent` handles health (100) and the died and changed events.
- `UAtlantaInteractorComponent`
- A spring-arm camera: 330 cm, shoulder offset, lag.

**Appearance** comes from `UAtlantaGameSettings`, which lists the mannequin mesh and animation
paths tried in order. If none is installed, a body made of primitives is used, so a fresh clone
is playable with no content at all.

## HUD

Slate, drawn by `AAtlantaHUD`. It reads game state each frame and holds none of its own:

- **Bottom left**: street and district (from `FAtlantaCityLayout::DescribeLocation`), a north-up minimap, a health bar with a damage trail, and the gait.
- **Bottom centre**: the interaction prompt with the key.
- **Death**: a scrim with the respawn countdown.
- **Menu**: Resume, *Quit to desktop*, and the controls list.

The palette is warm monochrome (ink, bone and muted grey). Red is reserved for low health.
Slate was chosen over UMG for Phase 1 because it keeps the whole HUD in reviewable C++ with no
binary widget assets. Phase 7 can move to UMG or CommonUI if designers need to own the layout.

## Configuration

| Settings class | Project Settings page | Stored in |
| --- | --- | --- |
| `UAtlantaGameSettings` | Game → Atlanta Game | `Config/DefaultGame.ini` |
| `UAtlantaCitySettings` | Game → Atlanta City | `Config/DefaultGame.ini` |

Input is built in code (`UAtlantaInputSubsystem`) rather than from `.uasset` input actions, so
bindings are diffable. Phase 7 adds rebinding through Enhanced Input user settings.

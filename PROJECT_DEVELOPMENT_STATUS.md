# Project Atlanta: development status

Last audit: 2026-12-09, against `main` at `982597c` plus the stabilization changes listed in
section 6. Update this file after every meaningful change.

## 1. How to read this file

Every item carries one of these states:

| State | Meaning |
| --- | --- |
| **Verified** | Seen working in Unreal Engine 5.8 on Windows (reported by the project owner) |
| **Written** | Code exists in the repository and passes the static checks (`Tools/validate_repo.py`), but nobody has run it in Unreal yet |
| **Partial** | Some of the feature exists; the gaps are listed |
| **Missing** | Nothing exists yet |
| **Broken** | Exists but does not work; the cause is listed |

The repository is developed on a Mac without Unreal Engine. Nothing in this repository can be
compiled or run there. Only the owner's Windows machine (`C:\dev\ProjectAtlanta`) compiles and
runs the game, so every "Written" item needs a Windows check before it counts as done.

## 2. What the owner verified on Windows

Reported on 2026-12-09 for the build in `C:\dev\ProjectAtlanta`:

- The project compiles and opens in Unreal Editor 5.8.
- Playing generates the Downtown district: buildings, roads, sidewalks, trees.
- The player character (placeholder body) moves; the HUD, minimap and the starting $500 show.
- About 36 actors exist in the generated scene.

Two fixes were made locally on Windows. Their state in this repository:

| Fix | State in the repository |
| --- | --- |
| `SAtlantaMinimap.cpp`: `Edge.Add(Edge[0])` and `Arrow.Add(Arrow[0])` passed a reference into the array being grown, which asserts at runtime | Fixed here too (first element copied into a local `FVector2f` before `Add`) |
| `AtlantaInventoryComponent.cpp`: `ForceNetUpdate()` called through a `const AActor*` | Not present in this repository: here the call goes through the non-const `GetOwner()`, which compiles. The Windows copy evidently had an intermediate version. Keep whichever compiles |

The Windows copy also has content that is not in Git (the repository has no `Content/` folder):
the surface material `M_AtlantaSurface` and the Third Person mannequins, if they were added. See
issue K2 in section 5.

## 3. Modules and dependencies

```
AtlantaInteraction          interactable/interactor components (no project dependencies)
   ^
AtlantaEconomy              player state (cash, bank, reputation, wanted), inventory,
   ^                        robbery site, lifestyle vendor, criminal contract point
AtlantaWorld                layout, runtime city generator, clock, sky, doors, light switches;
   ^                        also spawns the economy actors (vendors, contract points)
AtlantaGame                 game mode, player controller, character, movement, health, input,
   ^                        backend HTTP bridge (HTTP, Json)
AtlantaUI                   Slate HUD, minimap, pause menu (depends on Game, Economy, World, Interaction)
AtlantaAmbient              traffic cars and pedestrians (depends on World, Game, AIModule)
```

Outside Unreal: `Services/AtlantaBackend`, an ASP.NET Core 10 + PostgreSQL profile service, run
with `docker compose up` (`compose.yaml`, `.env.example`).

## 4. System audit

### World and city

| System | State | Notes |
| --- | --- | --- |
| Runtime city generator, 4×4 Downtown, deterministic seed | Verified | Same layout on every machine; only gameplay actors replicate |
| Streets, sidewalks, crosswalks, stop lines, street names, furniture | Verified (geometry) | All primitives in instanced static meshes |
| Buildings: towers, brick, stone, shop rows, parking, park, plaza, civic dome | Verified (geometry) | Box-built blockout. Not the semi-realistic target |
| Enterable convenience store and diner, doors, light switches | Written | Doors and switches replicate; not reported tested |
| Day/night cycle, world clock, HUD clock, `AtlantaSetTime` cheat | Written | Lighting values are untested guesses |
| Traffic signals switching on a shared plan | Written | |
| World Partition / HLOD / streaming | Missing | Runtime generation does not stream; needed before a second district |

### Ambient life

| System | State | Notes |
| --- | --- | --- |
| Traffic cars (lanes, turns, signals, braking for obstacles, client smoothing) | Written | Never spawned before this audit (no spawner existed). Spawner added, see section 6 |
| Pedestrians (sidewalk loops, crosswalks on green, RVO avoidance) | Written | Same: spawner added in this audit |

### Player

| System | State | Notes |
| --- | --- | --- |
| Third-person movement, camera, walk/run/sprint/crouch/jump | Verified (movement) | Crouch and sprint not individually reported |
| Health, fall damage, death, respawn | Written | |
| Mannequin body when the Third Person pack is installed, primitive body otherwise | Partial | Placeholder only; no realistic character, no customization |
| Interaction (prompt, E key, doors, switches, vendors) | Written | Unified component-based framework already exists (`AtlantaInteraction`) |

### Economy and progression

| System | State | Notes |
| --- | --- | --- |
| Cash $500, bank balance, reputation, wanted level on a replicated player state | Partial | $500 verified on the HUD. Deposit/withdraw exist as server methods only: no bank UI or ATM actor |
| Inventory component (server-only changes, owner-only replication) | Written | No inventory UI, no item definitions beyond IDs |
| Robbery site at the convenience store register | Written | |
| Lifestyle kiosks: car, jacket, studio listing, server-priced | Partial | Purchase records an ID only. The car cannot be driven, the jacket cannot be worn, the studio cannot be entered |
| Criminal delivery contract with cooldown and HUD objective | Written | |
| Transaction IDs / duplicate protection / history | Missing | Profile writes use optimistic revisions; individual transactions are not logged |

### Online and persistence

| System | State | Notes |
| --- | --- | --- |
| Listen-server multiplayer, replicated characters, doors, switches, economy | Written | No multiplayer session has been tested |
| Dedicated server target | Written | Needs a source-built engine |
| Backend profile API (load on login, save every 60 s and on logout, revision checks) | Written | Off unless `ATLANTA_BACKEND_URL` and `ATLANTA_BACKEND_SERVICE_TOKEN` are set on the server |
| Player identity / authentication (EOS) | Missing | Without it there is no stable account ID, so persistence cannot work across sessions |
| Matchmaking, instance management, friends, parties, chat | Missing | |

### UI

| System | State | Notes |
| --- | --- | --- |
| HUD: street, district, clock, minimap, health, gait, cash, wanted, contract objective, prompts | Partial | Street/minimap/cash verified; the rest written |
| Pause menu | Written | |
| Main menu, login, settings, map, inventory, vehicle and property screens | Missing | |

### Vehicles

| Part | State | Notes |
| --- | --- | --- |
| Drivable car `AAtlantaDrivableVehicle` (`Source/AtlantaGame/.../Vehicle/`) | Written | Arcade model (throttle, brake, reverse, bicycle steering, tyre grip, handbrake slide), swept collision with sliding, ground following over kerbs, chase camera. Primitive sedan body. No Chaos Vehicles, no damage, no audio, no lights switching |
| Enter / exit | Written | E at the driver's door (server: hide, attach, possess); E inside below ~15 km/h gets out beside the car (free spot checked) |
| Networking | Written | Driver's machine simulates and sends its pose at 20 Hz; the server checks top speed, distance per elapsed time and static walls, corrects otherwise; others interpolate. A listen host sees a remote driver's car step at 20 Hz (no smoothing on the host yet) |
| Ownership | Written | Car kiosk (block 0,3) charges once on the server; owners collect again for free; one delivered car per player in the parking aisle. Only the owner may drive it. Owned IDs persist with the profile; the parked car's position does not |
| Loaner cars | Written | Two cars anyone may drive, parked in the same aisle at start |
| HUD | Written | The gait chip shows km/h while driving; "Get out" prompt when slow enough |
| Player leaves while driving | Written | Car stays parked, the hidden character is removed |

### Jobs, housing, audio, Steam

All **Missing**: no jobs or mission framework beyond the single contract, no property ownership
beyond an ID, no audio at all, no Steam integration.

### Assets and art direction

The whole game is built from engine primitives (cubes, cylinders, spheres) and one surface
material. The target is grounded, semi-realistic graphics (see the master prompt), which needs
real meshes, materials and characters. No such assets are in the repository yet. This is the
largest gap between the current state and the vision, and it cannot be closed with code alone.

## 5. Known issues and architectural problems

| # | Issue | Impact | Plan |
| --- | --- | --- | --- |
| K1 | Code written since Phase 2 (ambient, economy, backend, contract) is not confirmed compiled | Compile errors are possible on the next Windows build | Owner pulls and compiles; errors are fixed from the compiler output |
| K2 | `Content/` is not in Git | A fresh clone lacks the surface material and mannequins; the game falls back to the engine material and primitive bodies | Commit `Content/Atlanta` through Git LFS once it exists on Windows |
| K3 | Local Windows fixes are not pushed | Pulling may conflict in `SAtlantaMinimap.cpp` | Stash local changes before pulling; the repository fix is equivalent |
| K4 | `AtlantaWorld` depends on `AtlantaEconomy` because the city subsystem spawns vendors and contract points | World generation and gameplay placement are coupled | Move gameplay placement into a gameplay-side spawner when the job/mission framework arrives (milestone 9) |
| K5 | The city is generated at runtime on `/Engine/Maps/Entry` | No World Partition, no editor placement, no streaming | Decide in milestone 4: bake the generator into an authored World Partition map |
| K6 | No identity provider | Backend persistence cannot key profiles across sessions | Milestone 13: EOS (needs Epic Developer Portal credentials from the owner) |
| K7 | No self-hosted runner | The "Build Windows" GitHub workflow queues forever | Register the Windows PC as a runner (BUILD.md) or build locally with `Tools/build-windows.ps1` |

## 6. Stabilization changes in this audit

- `SAtlantaMinimap.cpp`: the self-append fix described in section 2.
- New `UAtlantaAmbientSubsystem` (`Source/AtlantaAmbient`): spawns 20 cars and 28 pedestrians
  on the server when the generated city begins play, from `UAtlantaAmbientSettings`
  (Project Settings > Game > Atlanta Ambient). Before this, the ambient module had no spawner,
  so the district had no traffic or pedestrians.

Static checks: `python3 Tools/validate_repo.py` passes (6 modules, 0 errors). Not compiled.

## 6b. Milestone 6 (vehicles), first pass

See the Vehicles table in section 4. New files: `AtlantaDrivableVehicle.h/.cpp`,
`AtlantaVehicleSubsystem.h/.cpp`. Changed: `AAtlantaLifestyleVendor` (static
`OnVehicleDeliveryRequested` delegate, free collection for owners), `AAtlantaPlayerController`
(`PawnLeavingGame`, menu releases car input), `SAtlantaHUDOverlay` (speed, exit prompt).
Not compiled, not played. Handling values are first guesses and will need tuning in Play.

## 7. Next steps

1. Owner: pull, compile on Windows, report compiler errors and what is visible in Play
   (cars, pedestrians, day/night, store, diner, kiosks).
2. Fix whatever the compile and the first play test show (milestone 2 closes when the build is
   clean and the checklist in `DEVELOPMENT.md` passes).
3. Milestone 3: asset pipeline and art direction (see `PROJECT_ROADMAP.md`).

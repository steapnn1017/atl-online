# Project Atlanta

A multiplayer open-world crime sandbox for Windows, set in a fictionalized Atlanta.
Unreal Engine 5.8 and C++, with a server-authoritative design from the first line of code.

## Status: Phase 4 in progress

| Area | State |
| --- | --- |
| C++ modules, targets (game, editor, dedicated server) | Written |
| Third-person character: camera, walk, run, sprint, jump, crouch | Written, movement predicted for network play |
| Health, fall damage, death and respawn | Written, server-authoritative |
| Downtown district: 3×3 blocks generated at runtime | Written |
| Interaction framework, with doors as the first interactable | Written, validated on the server |
| Phase 2 city: larger Downtown, day/night cycle, traffic signals, diner, ambient actors | Code written; Windows build and multiplayer behavior not verified |
| Phase 3: replicated cash, bank balance, wanted level, reputation and inventory foundation | Code written; not persistent between sessions |
| Phase 3: convenience-store register robbery | Server-timed, server payout and cooldown; not yet tested in Unreal |
| HUD: location, minimap, health, gait, interaction prompt, cash, wanted level, pause menu | Written (Slate) |
| Phase 4: server-priced vehicle, clothing and property offer kiosks | Written; records ownership only, no vehicle driving / outfit visuals / apartment interior yet |
| Windows packaging script, CI validation and release workflows | Written |
| **Compiled and launched on Windows** | **Not yet.** The code was written on a machine without Unreal Engine. The first Windows build is the open Phase 1 item. See [docs/ROADMAP.md](docs/ROADMAP.md). |

Multiplayer code paths exist (replication, prediction, server RPCs) but **have not been tested**.
Banking has server-side deposit/withdraw methods but no usable ATM interface yet. There is no
police AI, gas-station robbery, vehicle theft or persistence yet. See [docs/ROADMAP.md](docs/ROADMAP.md).

## Quick start (Windows)

```powershell
git lfs install
git clone <repo-url> ProjectAtlanta
cd ProjectAtlanta
.\Tools\build-windows.ps1 -CompileOnly      # compile the editor target
start ProjectAtlanta.uproject                # open the editor, press Play
```

The full setup, including the optional content pack and the surface material, is in [BUILD.md](BUILD.md).

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move | W A S D | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A / Cross |
| Sprint (hold) | Left Shift | Left stick click |
| Walk (toggle) | Caps Lock | |
| Crouch (toggle) | C or Left Ctrl | B / Circle |
| Interact | E | X / Square |
| Menu | Esc or P (use P in the editor, where Esc stops play) | Start / Options |

## Repository layout

```
ProjectAtlanta.uproject     Project file (UE 5.8, Windows only)
Config/                     Engine, game and input settings
Source/
  AtlantaInteraction/       Interaction framework (interactor and interactable components)
  AtlantaWorld/             City layout, runtime city generation, doors, sky and lighting
  AtlantaGame/              Game mode, player controller, character, movement, health, input
  AtlantaUI/                HUD and pause menu (Slate)
  AtlantaEconomy/           Server-owned cash, wanted, reputation, inventory and robbery site
  AtlantaAmbient/           Ambient traffic and pedestrian actors (Phase 2 work in progress)
Tools/
  build-windows.ps1         Compile or package for Win64 (used locally and by CI)
  validate_repo.py          Repository checks that need no engine (used by CI)
  Setup/                    Unreal Python scripts that create required assets
.github/workflows/          validate.yml (every push), build-windows.yml (self-hosted runner, releases)
docs/                       Architecture, roadmap and technical risks
```

## Documentation

- [BUILD.md](BUILD.md): requirements, first-time setup, running, packaging, the CI runner
- [DEVELOPMENT.md](DEVELOPMENT.md): daily workflow, where things live, how to extend them
- [CONTRIBUTING.md](CONTRIBUTING.md): branches, commits, code rules, review checklist
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): modules, runtime flow, networking model
- [docs/ROADMAP.md](docs/ROADMAP.md): phases, open items and technical risks

## Assets and licensing

The repository contains no third-party art. The city is built from engine primitives and a
single material created by a script in this repository. The optional character mesh is Epic's
Third Person template content, which the Unreal Engine EULA allows in Unreal Engine projects.
Without it, the character uses a simple body made of primitives.
Street names refer to real Atlanta streets. Every business, brand and sign in the game is fictional.

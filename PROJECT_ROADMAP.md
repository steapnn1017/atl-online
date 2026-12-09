# Project Atlanta: roadmap

The production plan, in the milestone order of the master development prompt. Each milestone ends
with a Windows build that compiles and a play test of what it added. Current details per system
live in `PROJECT_DEVELOPMENT_STATUS.md`; the risk register and test log stay in `docs/ROADMAP.md`.

States: **Done** (verified on Windows), **In progress**, **Next**, **Planned**.

| # | Milestone | State | What exists / what closes it |
| --- | --- | --- | --- |
| 1 | Repository audit | Done | `PROJECT_DEVELOPMENT_STATUS.md` (2026-12-09) |
| 2 | Stabilize the current project | In progress | Minimap fix and ambient spawner pushed. Closes when everything since Phase 2 compiles on Windows and the `DEVELOPMENT.md` checklist passes |
| 3 | Visual direction and asset pipeline | Next | Content folder structure under Git LFS, licensed asset sources chosen, master materials (brick, concrete, glass, metal, wood, asphalt), replacing the single surface material |
| 4 | Downtown upgrade | Planned | Modular facades and entrances, real street props, lighting pass, decision on World Partition (bake the generator into an authored map) |
| 5 | Player character and animation | Planned | Realistic male/female skeletal meshes, Animation Blueprint, modular clothing, saved appearance |
| 6 | Vehicles and driving | In progress | Done in code (not compiled): own arcade model, enter/exit, kiosk ownership and delivery, loaners, speedometer. Left: tuning in Play, real car meshes (milestone 3), garage, damage, audio |
| 7 | Interaction | Planned | Extends the existing `AtlantaInteraction` framework: shops, ATMs, NPCs, properties |
| 8 | Economy and inventory | Planned | Bank/ATM UI, transaction IDs and history, item definitions as data assets, inventory UI |
| 9 | Jobs and activities | Planned | Data-driven mission framework (objectives, checkpoints, rewards, cooldowns); the criminal contract becomes its first user |
| 10 | Housing and businesses | Planned | Enterable owned apartments, storage, business revenue and management |
| 11 | UI and main menu | Planned | Main menu, settings (saved), full map, pause menu sections |
| 12 | Multiplayer sessions and dedicated servers | Planned | 32 players per instance, source-built engine for the server target, session tests |
| 13 | Backend and persistence | Planned | EOS identity, then the existing profile API in real use; backups and migrations |
| 14 | Social | Planned | Friends, parties, chat, blocking, reporting |
| 15 | Security and anti-cheat | Planned | Review of every RPC, rate limits, security logs |
| 16 | Performance | Planned | Profiling on minimum/mid/high hardware, scalability presets |
| 17 | Quality assurance | Planned | Automation and multiplayer tests, load tests |
| 18 | Steam release | Planned | Shipping build, Steamworks integration, store assets |

## What needs the owner

These cannot be done from code alone:

- **Every milestone**: compiling and play-testing on the Windows machine, and sending the compiler
  output or screenshots back.
- **Milestone 3**: choosing and buying/licensing asset packs (characters, vehicles, props). The
  code side prepares the folder structure, import rules and specifications.
- **Milestone 13**: an Epic Developer Portal product for EOS (product, sandbox, deployment and
  client IDs).
- **Milestone 18**: a Steamworks partner account and app ID.

## Long-term capacity

The target of 5,000 concurrent players is for the whole service across many 32–64 player
instances, not one server. It is not claimed until a load test shows it.

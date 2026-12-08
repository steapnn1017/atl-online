# Roadmap and technical risks

Each phase ends with a working, testable Windows build. A phase is finished only when its
build has been compiled, launched and checked against its exit criteria. Writing the code is not enough.

## Phase 1: Project foundation (code complete; Windows verification open)

| Item | State |
| --- | --- |
| UE 5.8 C++ project, four modules, game, editor and server targets | Code written |
| Git, Git LFS, `.gitignore`, `.gitattributes` | Done |
| Windows build configuration, packaging script | Written, not run |
| Third-person character, camera, walk, run, sprint, jump, crouch | Code written |
| Initial city block: Downtown, 3×3 blocks, a convenience store with interior | Code written |
| Interaction framework, doors | Code written |
| Initial HUD and pause menu | Code written |
| CI: validate (hosted), package and release (self-hosted) | Written. Validate passes locally. The runner is not set up yet |
| **Compiles and launches** | **Not verified.** Written without access to Unreal Engine |

**Open items to close Phase 1**

1. First compile on Windows with UE 5.8. Fix any API differences (see risk R1).
2. Run the surface material script. Add the Third Person character content. Commit both through LFS.
3. Go through the manual test checklist in DEVELOPMENT.md in single player.
4. Test two players on a listen server and on a dedicated server (source engine). Record the results here.
5. Register the self-hosted runner. Run *Build Windows* manually.
6. Tag `v0.1.0` and check that the release zip runs on a clean Windows PC without Unreal Engine.

**Exit criteria:** a downloaded release zip starts, the city appears, and every row of the manual checklist passes.

## Phase 2: Playable city (code written; Windows verification open)

The first explorable district at full scale: roads and buildings, traffic, pedestrians, a day/night
cycle, enterable buildings and basic environment interactions.

Current branch includes an expanded generated Downtown, a day/night cycle, traffic signal state,
an enterable diner with light switches, and ambient traffic/pedestrian actors. These changes have
not been compiled or run in Unreal. Before expanding the map, move from runtime generation to
authored World Partition maps (see R3). Evaluate ZoneGraph/Mass against the current ambient system
and the replication budget before committing to a city-scale approach.

## Phase 3: Core gameplay (in progress)

| Feature | State |
| --- | --- |
| AtlantaEconomy module; replicated owner-only cash, bank balance, reputation and inventory | Code written; Phase 5 persistence bridge added, not tested in Unreal |
| Wanted level replicated for the session, with timed decay | Code written; no police response yet |
| Modular robbery-site actor with server-side progress, presence check, payout and cooldown | Code written; first used at Peach State Mart register |
| Cash and wanted display in the Slate HUD | Code written; not tested in Unreal |
| Banking interactions/UI | Not implemented (server transaction methods only) |
| Gas station robbery | Not implemented |
| Police AI / dispatch / arrest | Not implemented |
| Basic vehicle theft | Not implemented |

All server-side economy mutations reject client-side calls and the robbery reward is selected on
the server. This is a gameplay foundation, not a complete economy or security certification.

## Phase 4: Lifestyle

| Feature | State |
| --- | --- |
| Server-priced lifestyle offers and owner-only replicated vehicle/property/clothing IDs | Code written; profile API can persist IDs when configured, not tested end to end |
| Runtime kiosks for Peachline S4, Peach State jacket and downtown studio listing | Code written; interaction prompts and authoritative purchase; no catalog menu yet |
| Driveable owned vehicles, test drive, customization, garage storage | Not implemented |
| Clothing equip visuals, character customization menu and saved outfits | Not implemented |
| Apartment ownership access, interior, storage and invitations | Not implemented |

The purchase registry is deliberately separate from ambient traffic actors. Do not treat a
vehicle purchase record as a driveable or persistent vehicle until Phase 4's remaining items pass
the Windows multiplayer test plan.

## Phase 5: Online (in progress; backend persistence slice written, EOS setup open)

| Feature | State |
| --- | --- |
| Dedicated server target and multiplayer actor replication foundations | Code written; requires source-built engine and network tests |
| ASP.NET Core 10 + PostgreSQL profile API, private bearer auth, input bounds, optimistic revisions | Code written; CI build added; not run locally yet |
| Unreal server-only profile load/save on login, every 60 s and logout | Code written using active Online Subsystem identity; not compiled/tested in UE |
| Economy locked until profile load; pause mutations after persistence errors | Code written; needs outage/conflict testing |
| EOS product identity and authentication | Not configured; needs Epic Developer Portal product/client credentials and Windows validation |
| Dedicated-server hosting fleet, player synchronization at scale, friends, crews | Not implemented |

The API is one backend service and one PostgreSQL database. The game client never receives the
service token and never connects to PostgreSQL. Local Docker Compose publishes only the API on
loopback and does not publish the database port. Production requires TLS, secrets from a server
secret manager, a least-privilege database role and a source-built Unreal dedicated-server runner.

## Phase 6: Criminal progression (in progress)

| Feature | State |
| --- | --- |
| Configured contract pickup/drop-off actors, including a sealed-case delivery | Code written; end-to-end Unreal test open |
| Fictional contraband item in the replicated inventory | `sealed_crate` granted/consumed server-side; persisted through profile API |
| Server-set cash, reputation and wanted reward | Code written; applied with item consumption in one server transaction |
| Per-player 5-minute contract cooldown and active objective in HUD | Stored in profile and shown in Slate; not yet load-tested |
| Multiple contract tiers/catalog data assets and black-market trading | Not implemented |
| Criminal business ownership and production/supply loops | Not implemented |
| Advanced robbery locations and police investigation/AI | Not implemented |

The initial contract is intentionally a small vertical slice. It must pass Windows multiplayer,
reconnect, duplicate-interaction, profile-outage and cooldown tests before adding higher-value
contracts or passive income.

## Phase 7: Polish

The full main-menu flow from the specification (branding, connecting, authentication, server
selection, character selection, onboarding), advanced UI, audio, scalability and graphics settings,
performance, bug fixing, a security review, save and load testing, and release packaging.

## Technical risks

| # | Risk | Impact | Mitigation |
| --- | --- | --- | --- |
| R1 | **No project C++ has been compiled in Unreal yet.** Some APIs may differ in UE 5.8: `SetCrouchedHalfHeight`, `UEnhancedInputLocalPlayerSubsystem::HasMappingContext`, `UInputMappingContext::MapKey` and modifier setup, Slate brushes/transforms, and the `Mono` typeface | Compile errors at the first build | Compile on Windows with UE 5.8, fix API differences, then keep the self-hosted Windows build workflow enabled |
| R2 | The city is spawned at runtime and marked net-addressable (`bNetStartup`, fixed names), so characters can use it as a movement base. This is a less common pattern than map-placed actors | Clients standing on generated geometry could be corrected or jitter | Test early (Phase 1 item 4). Fall back to a cooked map holding the same geometry |
| R3 | Runtime generation does not scale to a full city: no World Partition streaming, no HLOD, no artist placement | Memory, draw calls, iteration speed in Phase 2 | Generate the blockout into authored World Partition maps in Phase 2. Keep `FAtlantaCityLayout` as data for the minimap and street names |
| R4 | The dedicated server needs a source-built engine | Phase 5 server builds, CI time | Keep the runner on a source engine from Phase 5. Launcher engines are fine until then |
| R5 | One self-hosted runner | Single point of failure. Releases stall if it is down | Document the setup (BUILD.md) so it can be rebuilt. Add a second runner before Phase 5 |
| R6 | Self-hosted runner security | Code from a pull request could run on our machine | `build-windows.yml` runs only on manual dispatch and tags, never on pull requests. Keep it that way |
| R7 | Lumen and virtual shadow maps cost too much on mid-range PCs | Frame rate | Scalability presets and a settings menu in Phase 7. Profile each phase's build |
| R8 | Without a physics asset there is no ragdoll | Death looks stiff (the fallback body tips over) | The Third Person content includes a physics asset. Custom characters in Phase 4 need one |
| R9 | Git LFS storage and bandwidth quotas on GitHub | Blocked pushes or clones once content grows | Watch usage. Buy data packs or move LFS to a self-hosted server |
| R10 | Unity-build collisions and shadowing (C4456–C4459 are errors) | Builds that break depending on how files are grouped | `validate_repo.py` checks anonymous-namespace names and shadowing on every push |
| R11 | Real street names alongside fictional businesses | Legal exposure if real brands creep in | Only original brands and logos (CONTRIBUTING.md). Review signage in PRs |
| R12 | Online services (EOS, backend) and cheating | Account and economy integrity | Server-authoritative design from Phase 1. Every RPC is validated. Security review in Phase 7 |

## Test log

Record each verification run here: date, build, who ran it, result.

| Date | Build | What | Result |
| --- | --- | --- | --- |
| — | — | No compiled build has been run yet | — |

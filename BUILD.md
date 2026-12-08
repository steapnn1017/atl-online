# Building Project Atlanta

Everything here targets **Windows 10/11 x64**. The game is Windows-only. You can edit code and
docs on macOS or Linux, but you need Windows to compile, run or package.

## Requirements

| Tool | Version | Notes |
| --- | --- | --- |
| Unreal Engine | 5.8 | Epic Games Launcher install, or built from source (needed only for the dedicated server target) |
| Visual Studio | 2022 17.14+ or 2026 | Workload "Game development with C++", component "MSVC v14.50 (or newer)" |
| Windows SDK | 10.0.26100 or newer | Installed with Visual Studio |
| .NET SDK | 10.0 LTS for `Services/AtlantaBackend`; UnrealBuildTool runtime follows UE 5.8 | Install .NET 10 SDK for backend development |
| Docker Desktop | Current stable | Optional; local PostgreSQL/API via Compose |
| Git | 2.40+ | |
| Git LFS | 3.x | `git lfs install` once per machine. On macOS: `brew install git-lfs` |
| Python | 3.10+ | Optional, to run `Tools/validate_repo.py` locally |

Disk: around 150 GB for the engine plus about 30 GB for the project with Intermediate and DerivedDataCache.

## First-time setup

### 1. Clone with LFS

```powershell
git lfs install
git clone <repo-url> ProjectAtlanta
cd ProjectAtlanta
git lfs pull
```

If the clone was made without LFS, every `.uasset` is a small text pointer and the editor
reports it as corrupt. `Tools/build-windows.ps1` checks for this and stops with a clear message.

### 2. Compile

Pick one of these:

- **Script**: `.\Tools\build-windows.ps1 -CompileOnly`. Set `UE_ROOT` if the engine is not in
  `C:\Program Files\Epic Games\UE_5.8`, for example `$env:UE_ROOT = 'D:\Epic\UE_5.8'`.
- **Visual Studio**: right-click `ProjectAtlanta.uproject` → *Generate Visual Studio project files*,
  open `ProjectAtlanta.sln`, select *Development Editor | Win64* and build `ProjectAtlanta`.
- **Double-click** `ProjectAtlanta.uproject`. The editor offers to build the missing modules.

### 3. Character content (optional, recommended)

Without these assets the player is a simple body made of primitives, and every system still
works. To get the animated mannequin:

1. In the Epic Games Launcher, create a new **Third Person** project (C++ or Blueprint) with UE 5.8, anywhere outside this repo.
2. Open it. In the Content Browser, right-click `Content/Characters` → *Asset Actions* → *Migrate…* and pick this repo's `Content` folder.
3. Delete the temporary project.

The game loads the mesh and animation blueprint from the paths in
*Project Settings → Game → Atlanta Game*. The defaults cover both the UE 5.0–5.3 and the UE 5.4+ template layouts.

### 4. City surface material

The city is drawn with one parameterised material. Create it once:

1. Open the project in the editor.
2. *Tools → Execute Python Script…* → `Tools/Setup/create_surface_material.py`.
3. Check the Output Log for `M_AtlantaSurface is ready`.

Until this step is done, the city renders with the engine's basic shape material, all in one
colour, and logs a warning that names the script. Re-running the script is safe because it rebuilds the asset in place.

### 5. Commit the content

```powershell
git add Content
git commit -m "Add character content and surface material"
```

`.gitattributes` routes `*.uasset` and `*.umap` through LFS. Check with `git lfs ls-files`.
Packaged builds and CI expect these assets, so commit them before tagging a release.

### 6. Local backend (Phase 5)

Install the .NET 10 SDK and Docker Desktop. Copy `.env.example` to `.env` and replace both values
with randomly generated secrets. The `.env` file is ignored by Git. Start the private profile API
and PostgreSQL for local development:

```powershell
docker compose up --build
```

The API binds only to `127.0.0.1:8085`; PostgreSQL has no host-published port. In the local game
server process, set `ATLANTA_BACKEND_URL=http://127.0.0.1:8085`,
`ATLANTA_BACKEND_SERVICE_TOKEN` to the same token, and `ATLANTA_BACKEND_ALLOW_HTTP_DEV=1`.
Shipping builds refuse HTTP. In production, use HTTPS and a server secret manager. Configure the API database connection with
`SSL Mode=VerifyFull` and a trusted root certificate path. The database
schema is initialized only on the first creation of the local Docker volume; production must apply
versioned schema changes through deployment operations.

Build the API separately with `dotnet build Services/AtlantaBackend/AtlantaBackend.csproj -c Release`.
The game server uses its active Unreal Online Subsystem ID. EOS is not configured in the project
yet, so cross-session persistence requires EOS product/client setup and a Windows test before it is
available to players.

Criminal contract pickup/drop-off pairs are configured in *Project Settings → Game → Atlanta City →
Criminal Progression*. Keep contract IDs and contraband item IDs unique and ASCII alphanumeric with
`_`, `-` or `.` separators. The server validates these identifiers before spawning the points.

## Running

### In the editor

Press **Play**. The editor starts on the engine's empty `Entry` map, and the game mode generates
the Downtown district before the first player spawns.

Press **P** for the menu. Esc stops Play-In-Editor.

Two players on one machine: open *Play → Advanced Settings*, set *Number of Players* to 2 and
*Net Mode* to *Play As Listen Server*. **This path has not been tested yet.**

### Standalone and dedicated server

```powershell
$Editor = "$env:UE_ROOT\Engine\Binaries\Win64\UnrealEditor.exe"
$Project = "$PWD\ProjectAtlanta.uproject"

& $Editor $Project -game -log -windowed -ResX=1600 -ResY=900   # standalone game
& $Editor $Project -server -log                                 # dedicated server, port 7777
& $Editor $Project 127.0.0.1 -game -log -windowed               # client connecting to it
```

### Developer console commands

Open the console with the `~` key.

| Command | Effect | Builds |
| --- | --- | --- |
| `AtlantaHurtSelf 25` | Damages your own character through a server RPC (positive amounts, capped at 1000) to test health, death and respawn | All except Shipping |
| `stat fps`, `stat unit` | Frame time | All except Shipping |

## Packaging

```powershell
.\Tools\build-windows.ps1                              # Development package
.\Tools\build-windows.ps1 -Configuration Shipping      # Shipping package
.\Tools\build-windows.ps1 -IncludeServer               # also the dedicated server (engine built from source)
```

The output goes to `Packaged\<Configuration>\Windows\`. Run `ProjectAtlanta.exe` from there.
Players do not need Unreal Engine. `-prereqs` puts the Visual C++ redistributable installer in the package.

The script warns when the surface material or the character content is missing. It packages
anyway with the fallbacks.

## CI

| Workflow | Runs on | Trigger | Does |
| --- | --- | --- | --- |
| `validate.yml` | GitHub-hosted Ubuntu | Every push to `main`, every PR | Repository checks, Python compile, PowerShell parse, .NET 10 backend build |
| `build-windows.yml` | Self-hosted Windows runner | Manual (*Run workflow*), or push of a `v*` tag | Compile, package, upload a zip artifact. On tags, a Shipping build published as a GitHub Release |

Release:

```powershell
git tag v0.1.0
git push origin v0.1.0
```

### Self-hosted Windows runner

GitHub-hosted runners do not include Unreal Engine, so packaging runs on our own machine.

1. Install Unreal Engine 5.8, Visual Studio (as above), Git and Git LFS on the build machine.
2. Set a machine environment variable `UE_ROOT` to the engine folder.
3. In GitHub: *Settings → Actions → Runners → New self-hosted runner → Windows x64*, and follow the steps.
   When asked for labels, add `unreal`. The labels `self-hosted`, `Windows` and `X64` are added automatically.
4. Install the runner as a service (`.\svc.cmd install`, `.\svc.cmd start`) under an account that can read `UE_ROOT`.
5. Use a short work folder such as `C:\a`, so that Unreal's path length limit is not reached.
6. Start *Build Windows* manually once and check that the artifact appears.

The release job uses only the built-in `GITHUB_TOKEN`. No secrets are needed.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| "The following modules are missing or built with a different engine version" | Compile first (step 2). If the editor's rebuild fails, open the log it points to |
| Editor reports assets as corrupt or "not a package" | LFS pointers: run `git lfs pull` |
| The whole city is one grey colour | Run step 4 |
| The player is a simple body instead of the mannequin | Run step 3. The log says once that players use the primitive body |
| Server target fails to build | Launcher engines cannot build Server targets. Use an engine built from source |
| Packaging fails at cook with a path error | Clone to a short path such as `C:\dev\atl` |

# Contributing

## Branches and commits

- `main` must always compile and pass `validate.yml`.
- Work on short-lived branches: `feature/…`, `fix/…`, `docs/…`. Merge through a pull request.
- Write commit subjects in the imperative and under 72 characters: `Add gas station robbery trigger`.
- One concern per pull request. Keep generated files, Intermediate folders and binaries out of git (`.gitignore` handles this).

## Before you open a pull request

- [ ] It compiles: `.\Tools\build-windows.ps1 -CompileOnly`, plus `-IncludeServer` if you touched replication and have a source engine
- [ ] `python Tools/validate_repo.py` passes
- [ ] You ran the parts of the manual test checklist in [DEVELOPMENT.md](DEVELOPMENT.md) that your change affects, and listed them in the PR
- [ ] Networked changes were tried with two players, or the PR says they were not
- [ ] Docs are updated if you changed controls, settings, build steps or architecture

## Code rules

These follow the project specification. Reviewers enforce them.

**Unreal conventions.** Use `A`, `U`, `F`, `E`, `I` and `S` prefixes, `PascalCase`, and `b` for bools.
Use `TObjectPtr` for `UPROPERTY` object members. Prefer `TWeakObjectPtr` for references that should not keep objects alive.

**Modules.** Dependencies point one way:
`AtlantaInteraction ← AtlantaWorld ← AtlantaGame ← AtlantaUI`. A lower module never includes a
higher one. If it seems to need to, add a delegate or a setting instead (see how the game mode loads
the HUD class by path). New gameplay systems such as inventory or wanted level get their own module
once they are bigger than a couple of classes.

**Public API.** Types in a module's `Public/` folder carry the module's `_API` macro. The
`.generated.h` include is the last include in a header.

**Server authority.** Every server RPC validates its input: it rejects NaN and out-of-range
values and checks ownership. Clients never change gameplay state directly. Development cheats live
behind `#if !UE_BUILD_SHIPPING` and are still validated.

**Unity builds.** Unreal compiles many `.cpp` files of a module as one translation unit. So:

- Names in anonymous namespaces must be unique across the whole module. Prefix them with the
  file's subject (`AtlantaMenuButtonStyle`, not `ButtonStyle`).
- Never reuse such a name for a local variable. Shadowing (C4456–C4459) is a compile error in UE5.
- `validate_repo.py` checks both rules. Do not silence it. Rename instead.

**Data over code.** Tunables are `UPROPERTY` values with units and clamps, or project settings.
Avoid magic numbers buried inside functions.

**Honesty.** No buttons or menu entries that do nothing. No placeholder system described as
finished. If something is partial, the code comment and the PR say so.

**Comments.** Explain why, and anything non-obvious about networking or coordinate spaces. Do not narrate the code.

## Assets

- Binary assets go through Git LFS automatically (see `.gitattributes`). Run `git lfs ls-files` to check.
- **No copyrighted content without a licence.** Use original work, Epic content allowed by the
  Unreal Engine EULA, or assets with a licence that permits commercial redistribution, and note
  the source in the PR.
- No real brands or logos. Businesses, vehicles and products in the game are original and fictional.
- Name assets with type prefixes: `M_` material, `MI_` material instance, `SM_` static mesh,
  `SK_` / `SKM_` skeletal mesh, `T_` texture, `ABP_` animation blueprint, `BP_` blueprint.

## New dependencies

Before you add a plugin, an engine module or a third-party library, explain in the PR why the
project needs it, what it costs (licence, size, platforms) and what the alternative was.
Update [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) when it is merged.

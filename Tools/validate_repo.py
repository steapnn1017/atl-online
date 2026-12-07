#!/usr/bin/env python3
"""Static checks for Project Atlanta that run without Unreal Engine.

Run from anywhere:  python3 Tools/validate_repo.py
Exit code 0 means every check passed; 1 means at least one error was reported.

What it checks:
  * the project file, targets, configs, docs and workflows exist and are well formed
  * every module listed in the .uproject has a Build.cs and is built by every target
  * every reflected header includes its own .generated.h, and includes it last
  * public UCLASS / USTRUCT declarations in Public/ carry the module's _API macro
  * every project include resolves to a header of the same module or of a module the
    including module depends on (Build.cs), so a missing dependency fails here, not on Windows
  * names declared in anonymous namespaces are unique within a module and are not reused as
    local variables in the module (unity builds merge .cpp files; MSVC treats the resulting
    shadowing, C4456-C4459, as an error in UE5)

It is deliberately conservative: it cannot replace a real compile, see BUILD.md.
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Source"

REQUIRED_FILES = [
    "ProjectAtlanta.uproject",
    ".gitignore",
    ".gitattributes",
    "README.md",
    "BUILD.md",
    "DEVELOPMENT.md",
    "CONTRIBUTING.md",
    "docs/ARCHITECTURE.md",
    "docs/ROADMAP.md",
    "Config/DefaultEngine.ini",
    "Config/DefaultGame.ini",
    "Config/DefaultInput.ini",
    "Source/ProjectAtlanta.Target.cs",
    "Source/ProjectAtlantaEditor.Target.cs",
    "Source/ProjectAtlantaServer.Target.cs",
    ".github/workflows/validate.yml",
    ".github/workflows/build-windows.yml",
    "Tools/build-windows.ps1",
    "Tools/Setup/create_surface_material.py",
]

# Folders under a module's Public/Private that project includes may start with.
INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)
REFLECTED_RE = re.compile(r"^\s*(UCLASS|USTRUCT|UENUM|UINTERFACE)\s*\(", re.MULTILINE)
DECL_RE = re.compile(r"^\s*(UCLASS|USTRUCT)\s*\([^)]*\)\s*\n\s*(class|struct)\s+(\w+)(?:\s+(\w+))?", re.MULTILINE)

errors: list[str] = []
warnings: list[str] = []


def error(message: str) -> None:
    errors.append(message)


def rel(path: Path) -> str:
    return str(path.relative_to(ROOT))


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def check_required_files() -> None:
    for name in REQUIRED_FILES:
        if not (ROOT / name).is_file():
            error(f"missing required file: {name}")


def load_modules() -> dict[str, Path]:
    uproject = ROOT / "ProjectAtlanta.uproject"
    try:
        data = json.loads(uproject.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        error(f"ProjectAtlanta.uproject is not valid JSON: {exc}")
        return {}

    if not data.get("EngineAssociation"):
        error("ProjectAtlanta.uproject has no EngineAssociation")

    modules: dict[str, Path] = {}
    for module in data.get("Modules", []):
        name = module.get("Name", "")
        module_dir = SOURCE / name
        if not (module_dir / f"{name}.Build.cs").is_file():
            error(f"module {name} is listed in the .uproject but has no Source/{name}/{name}.Build.cs")
            continue
        modules[name] = module_dir

    for build_cs in SOURCE.glob("*/*.Build.cs"):
        if build_cs.parent.name not in modules:
            error(f"{rel(build_cs)} is not listed in ProjectAtlanta.uproject")
    return modules


def check_targets(modules: dict[str, Path]) -> None:
    for target in SOURCE.glob("*.Target.cs"):
        text = target.read_text(encoding="utf-8")
        for name in modules:
            if f'"{name}"' not in text:
                error(f"{rel(target)} does not build module {name} (ExtraModuleNames)")


def module_dependencies(module_dir: Path) -> set[str]:
    text = strip_comments((module_dir / f"{module_dir.name}.Build.cs").read_text(encoding="utf-8"))
    return set(re.findall(r'"(\w+)"', text))


def header_index(modules: dict[str, Path]) -> dict[str, set[str]]:
    """Maps an include path, as written relative to Public/ or Private/, to the owning modules."""
    index: dict[str, set[str]] = {}
    for name, module_dir in modules.items():
        for folder in ("Public", "Private"):
            base = module_dir / folder
            for header in base.rglob("*.h"):
                key = header.relative_to(base).as_posix()
                index.setdefault(key, set()).add(f"{name}:{folder}")
    return index


def check_includes(modules: dict[str, Path]) -> None:
    index = header_index(modules)
    for name, module_dir in modules.items():
        deps = module_dependencies(module_dir)
        for source in list(module_dir.rglob("*.h")) + list(module_dir.rglob("*.cpp")):
            text = strip_comments(source.read_text(encoding="utf-8"))
            for include in INCLUDE_RE.findall(text):
                if include.endswith(".generated.h") or include not in index:
                    continue  # engine header, or generated
                owners = index[include]
                visible = {f"{name}:Public", f"{name}:Private"} | {f"{dep}:Public" for dep in deps}
                if not owners & visible:
                    error(f"{rel(source)} includes \"{include}\" from {sorted(owners)}, "
                          f"which {name} cannot see (add the module to {name}.Build.cs or move the header)")
                if name not in {owner.split(':')[0] for owner in owners} and source.suffix == ".h" \
                        and source.is_relative_to(module_dir / "Public"):
                    owner_modules = {owner.split(':')[0] for owner in owners}
                    public_deps = set(re.findall(r'"(\w+)"', public_dependency_block(module_dir)))
                    if not owner_modules & public_deps:
                        error(f"public header {rel(source)} includes \"{include}\" from a private dependency")


def public_dependency_block(module_dir: Path) -> str:
    text = strip_comments((module_dir / f"{module_dir.name}.Build.cs").read_text(encoding="utf-8"))
    match = re.search(r"PublicDependencyModuleNames\.AddRange\((.*?)\);", text, flags=re.DOTALL)
    return match.group(1) if match else ""


def check_reflection(modules: dict[str, Path]) -> None:
    for name, module_dir in modules.items():
        api = f"{name.upper()}_API"
        for header in module_dir.rglob("*.h"):
            text = strip_comments(header.read_text(encoding="utf-8"))
            if not REFLECTED_RE.search(text):
                continue
            expected = f"{header.stem}.generated.h"
            includes = INCLUDE_RE.findall(text)
            if expected not in includes:
                error(f"{rel(header)} has reflected types but does not include {expected}")
            elif includes[-1] != expected:
                error(f"{rel(header)}: {expected} must be the last include")
            if header.is_relative_to(module_dir / "Public"):
                for _, _, first, second in DECL_RE.findall(text):
                    if first != api:
                        error(f"{rel(header)}: public type {second or first} is missing {api}")


ANON_BLOCK_RE = re.compile(r"^namespace\s*\n\{\n(.*?)^\}", re.MULTILINE | re.DOTALL)
ANON_NAME_RES = [
    re.compile(r"^\t(?:inline[ \t]+)?(?:static[ \t]+)?(?:constexpr|const)[ \t]+[\w:<>]+[ \t]*\*?[ \t]*(\w+)[ \t]*(?:=|\[|\{|\()", re.MULTILINE),
    re.compile(r"^\t(?:template[ \t]*<[^>\n]*>[ \t]*\n\t)?[\w:<>\*&]+(?:[ \t]+[\w:<>\*&]+)*[ \t]+\*?&?(\w+)[ \t]*\([^;\n]*$", re.MULTILINE),
    re.compile(r"^\t(?:class|struct|enum class|enum)[ \t]+(\w+)", re.MULTILINE),
]
LOCAL_DECL_TEMPLATE = r"(?:^|[\s(,])(?:const\s+)?(?:auto|bool|int32|uint8|float|double|FVector|FVector2D|FBox2D|FRotator|FQuat|FText|FString)\s*&?\s+{name}\s*[=;{{(,)]"


def anonymous_names(text: str) -> set[str]:
    names: set[str] = set()
    for block in ANON_BLOCK_RE.findall(text):
        for pattern in ANON_NAME_RES:
            names.update(pattern.findall(block))
    # Macros such as SLATE_BEGIN_ARGS look like declarations to these patterns.
    return {name for name in names if name != "operator" and not name.isupper()}


def check_unity_names(modules: dict[str, Path]) -> None:
    for name, module_dir in modules.items():
        sources = sorted(module_dir.rglob("*.cpp"))
        owners: dict[str, Path] = {}
        for source in sources:
            text = strip_comments(source.read_text(encoding="utf-8"))
            for anon in anonymous_names(text):
                if anon in owners:
                    error(f"anonymous-namespace name '{anon}' is defined in both {rel(owners[anon])} and {rel(source)} "
                          f"(module {name} is compiled as a unity build)")
                else:
                    owners[anon] = source
        for source in sources:
            text = strip_comments(source.read_text(encoding="utf-8"))
            for anon, owner in owners.items():
                if owner == source:
                    continue
                if re.search(LOCAL_DECL_TEMPLATE.format(name=re.escape(anon)), text, flags=re.MULTILINE):
                    error(f"{rel(source)} declares a variable named '{anon}', which shadows the anonymous-namespace "
                          f"name from {rel(owner)} in a unity build")


def check_workflows() -> None:
    for workflow in (ROOT / ".github/workflows").glob("*.yml"):
        text = workflow.read_text(encoding="utf-8")
        if "\t" in text:
            error(f"{rel(workflow)} contains tabs (YAML needs spaces)")
        for key in ("on:", "jobs:"):
            if key not in text:
                error(f"{rel(workflow)} has no '{key}' section")


def check_ini_files() -> None:
    for ini in (ROOT / "Config").glob("*.ini"):
        for number, line in enumerate(ini.read_text(encoding="utf-8").splitlines(), start=1):
            stripped = line.strip()
            if not stripped or stripped.startswith((";", "#", "[")):
                continue
            if "=" not in stripped:
                error(f"{rel(ini)}:{number} is neither a section, a comment nor a key=value line")


def main() -> int:
    check_required_files()
    modules = load_modules()
    if modules:
        check_targets(modules)
        check_includes(modules)
        check_reflection(modules)
        check_unity_names(modules)
    check_workflows()
    check_ini_files()

    for message in warnings:
        print(f"warning: {message}")
    for message in errors:
        print(f"error: {message}")
    cpp_files = sum(1 for _ in SOURCE.rglob("*.cpp"))
    headers = sum(1 for _ in SOURCE.rglob("*.h"))
    print(f"checked {len(modules)} modules, {headers} headers, {cpp_files} source files: "
          f"{len(errors)} error(s), {len(warnings)} warning(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())

"""Create the material every generated city surface is drawn with.

Run inside the Unreal Editor (Python Script Plugin is enabled in ProjectAtlanta.uproject):

    Tools > Execute Python Script... > Tools/Setup/create_surface_material.py

or from the editor's Output Log console (Cmd: "py"):

    py "<repo>/Tools/Setup/create_surface_material.py"

The script is idempotent: if the asset already exists its graph is rebuilt in place,
so re-running it after a change here keeps every reference to the asset intact.

Contract with C++ (AtlantaSurfaces.cpp / UAtlantaCitySettings::SurfaceMaterial):
    Color     vector  -> Base Color, and Emissive Color (multiplied by Emissive)
    Roughness scalar  -> Roughness
    Metallic  scalar  -> Metallic
    Emissive  scalar  -> strength of the emissive term (0 = not lit)
The material must allow instanced static meshes because the city is drawn with ISMs.
"""

import unreal

PACKAGE_PATH = "/Game/Atlanta/Materials"
ASSET_NAME = "M_AtlantaSurface"
ASSET_PATH = f"{PACKAGE_PATH}/{ASSET_NAME}"

mel = unreal.MaterialEditingLibrary


def load_or_create_material() -> unreal.Material:
    if unreal.EditorAssetLibrary.does_asset_exist(ASSET_PATH):
        material = unreal.EditorAssetLibrary.load_asset(ASSET_PATH)
        if not isinstance(material, unreal.Material):
            raise RuntimeError(f"{ASSET_PATH} exists but is not a Material; move it away and run again.")
        mel.delete_all_material_expressions(material)
        unreal.log(f"Rebuilding existing {ASSET_PATH}")
        return material

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = asset_tools.create_asset(ASSET_NAME, PACKAGE_PATH, unreal.Material, unreal.MaterialFactoryNew())
    if material is None:
        raise RuntimeError(f"Could not create {ASSET_PATH}.")
    unreal.log(f"Created {ASSET_PATH}")
    return material


def scalar_parameter(material: unreal.Material, name: str, default: float, x: int, y: int):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def build_graph(material: unreal.Material) -> None:
    color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, -200)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))

    roughness = scalar_parameter(material, "Roughness", 0.8, -600, 0)
    metallic = scalar_parameter(material, "Metallic", 0.0, -600, 120)
    emissive = scalar_parameter(material, "Emissive", 0.0, -600, 240)

    emissive_color = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 200)
    mel.connect_material_expressions(color, "", emissive_color, "A")
    mel.connect_material_expressions(emissive, "", emissive_color, "B")

    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(emissive_color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def main() -> None:
    material = load_or_create_material()
    build_graph(material)

    # The city is rendered with instanced static meshes; without this flag the engine
    # falls back to the default material on every instance.
    material.set_editor_property("used_with_instanced_static_meshes", True)

    mel.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {ASSET_PATH}.")
    unreal.log(f"{ASSET_PATH} is ready. Commit Content/Atlanta/Materials/{ASSET_NAME}.uasset (Git LFS).")


main()

"""Creates /Game/Devour/UI/M_UI_DevourRing, the UI material that fills the devour ring clockwise from the top.

Parameters: Ring (the T_HUD_Devour_Ring_Fill texture) and Percent (0 to 1).
Run with the editor closed, from the project folder:
  UnrealEditor-Cmd.exe Devour.uproject -run=pythonscript -script="<full path to>/Tools/Make-UiMaterials.py" -unattended -nullrhi
Safe to run again: the material graph is rebuilt.
"""
import unreal

FOLDER = "/Game/Devour/UI"
NAME = "M_UI_DevourRing"
edit = unreal.MaterialEditingLibrary

material = unreal.load_asset("%s/%s" % (FOLDER, NAME)) if unreal.EditorAssetLibrary.does_asset_exist("%s/%s" % (FOLDER, NAME)) else None
if not material:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
edit.delete_all_material_expressions(material)
material.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

texture = edit.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
texture.set_editor_property("parameter_name", "Ring")
texture.set_editor_property("texture", unreal.load_asset("/Game/Devour/UI/Textures/Hud/T_HUD_Devour_Ring_Fill"))

uv = edit.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, 300)
percent = edit.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, 450)
percent.set_editor_property("parameter_name", "Percent")
percent.set_editor_property("default_value", 1.0)

sweep = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -600, 320)
inputs = []
for name in ("UV", "Percent", "Alpha"):
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", name)
    inputs.append(pin)
sweep.set_editor_property("inputs", inputs)
sweep.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
sweep.set_editor_property("code",
    "float2 d = UV - 0.5;\n"
    "float turn = frac(atan2(d.x, -d.y) / 6.2831853 + 1.0);\n"
    "return turn <= Percent ? Alpha : 0.0;")
edit.connect_material_expressions(uv, "", sweep, "UV")
edit.connect_material_expressions(percent, "", sweep, "Percent")
edit.connect_material_expressions(texture, "A", sweep, "Alpha")

edit.connect_material_property(texture, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
edit.connect_material_property(sweep, "", unreal.MaterialProperty.MP_OPACITY)
edit.recompile_material(material)
unreal.log("UIMAT saved %s: %s" % (NAME, unreal.EditorAssetLibrary.save_loaded_asset(material)))

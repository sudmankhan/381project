"""Creates /Game/Devour/Materials/M_DevourGuardShield, the warm amber, pulsing, see-through shield on a ready Bulwark guard.

Run it with the editor closed, from the project folder:
  UnrealEditor-Cmd.exe Devour.uproject -run=pythonscript -script="Tools/Create-GuardShieldMaterial.py" -EnablePlugins=PythonScriptPlugin -unattended -nullrhi
Safe to run again: the material is rebuilt from scratch.

Parameters the game drives at runtime:
  Fade   0..1  how much of the shield is showing (it fades in and out)
  Flash  0..1  a bright spike when a block lands
Parameters you can tune in the material:
  Color, Strength (glow), Opacity (how see-through the body is), EdgePower (how tight the bright rim is),
  PulseSpeed (pulses per second), PulseDepth (0 steady .. 1 fades right out at the low point)
"""
import unreal

PACKAGE = "/Game/Devour/Materials"
NAME = "M_DevourGuardShield"
lib = unreal.MaterialEditingLibrary

# start clean so a rerun doesn't stack nodes
if unreal.EditorAssetLibrary.does_asset_exist("%s/%s" % (PACKAGE, NAME)):
    unreal.EditorAssetLibrary.delete_asset("%s/%s" % (PACKAGE, NAME))

material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    NAME, PACKAGE, unreal.Material, unreal.MaterialFactoryNew())

# a glowing, see-through, unlit shell seen from both sides
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided", True)


def node(cls, x, y):
    return lib.create_material_expression(material, cls, x, y)


def scalar(name, default, x, y):
    n = node(unreal.MaterialExpressionScalarParameter, x, y)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("default_value", default)
    return n


def link(a, b, b_input, a_output=""):
    lib.connect_material_expressions(a, a_output, b, b_input)


# warm amber, like the torchlight but clean enough to read against it
color = node(unreal.MaterialExpressionVectorParameter, -900, -300)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.36, 0.015, 1.0))
strength = scalar("Strength", 1.6, -900, -150)
opacity = scalar("Opacity", 0.12, -900, 200)
fade = scalar("Fade", 1.0, -900, 350)
flash = scalar("Flash", 0.0, -900, 500)
edge_power = scalar("EdgePower", 2.5, -900, 650)
pulse_speed = scalar("PulseSpeed", 0.9, -900, 850)
pulse_depth = scalar("PulseDepth", 0.55, -900, 1000)

# a rim that glows where the surface turns away from the camera, so the shield has an outline instead of a flat blob
fresnel = node(unreal.MaterialExpressionFresnel, -650, 650)
link(edge_power, fresnel, "ExponentIn")

# body see-through, rim much more solid:   Opacity * (0.35 + 0.65 * Fresnel)
rim_scale = node(unreal.MaterialExpressionConstant, -650, 520)
rim_scale.set_editor_property("r", 0.65)
rim_mul = node(unreal.MaterialExpressionMultiply, -450, 600)
link(fresnel, rim_mul, "A")
link(rim_scale, rim_mul, "B")
base = node(unreal.MaterialExpressionConstant, -450, 480)
base.set_editor_property("r", 0.35)
shape = node(unreal.MaterialExpressionAdd, -250, 540)
link(base, shape, "A")
link(rim_mul, shape, "B")

body = node(unreal.MaterialExpressionMultiply, -50, 300)
link(opacity, body, "A")
link(shape, body, "B")

# the slow breathing:   1 - PulseDepth * (0.5 + 0.5 * sin(Time * PulseSpeed))
time = node(unreal.MaterialExpressionTime, -900, 780)
beats = node(unreal.MaterialExpressionMultiply, -700, 820)
link(time, beats, "A")
link(pulse_speed, beats, "B")
wave = node(unreal.MaterialExpressionSine, -540, 820)
wave.set_editor_property("period", 1.0)
link(beats, wave, "")
half = node(unreal.MaterialExpressionConstant, -540, 900)
half.set_editor_property("r", 0.5)
wave_half = node(unreal.MaterialExpressionMultiply, -380, 840)
link(wave, wave_half, "A")
link(half, wave_half, "B")
wave_unit = node(unreal.MaterialExpressionAdd, -220, 860)
link(wave_half, wave_unit, "A")
link(half, wave_unit, "B")
dip = node(unreal.MaterialExpressionMultiply, -60, 900)
link(pulse_depth, dip, "A")
link(wave_unit, dip, "B")
pulse = node(unreal.MaterialExpressionOneMinus, 100, 900)
link(dip, pulse, "")

pulsed_body = node(unreal.MaterialExpressionMultiply, 60, 300)
link(body, pulsed_body, "A")
link(pulse, pulsed_body, "B")

# a block flash makes the whole thing more solid for an instant
flash_opacity = node(unreal.MaterialExpressionAdd, 150, 400)
link(pulsed_body, flash_opacity, "A")
link(flash, flash_opacity, "B")
clamp = node(unreal.MaterialExpressionSaturate, 330, 400)
link(flash_opacity, clamp, "")
final_opacity = node(unreal.MaterialExpressionMultiply, 500, 400)
link(clamp, final_opacity, "A")
link(fade, final_opacity, "B")

# glow: amber * Strength, breathing with the pulse, kicked brighter by the flash and tied to the rim
glow = node(unreal.MaterialExpressionMultiply, -450, -230)
link(color, glow, "A")
link(strength, glow, "B")
flash_boost = node(unreal.MaterialExpressionAdd, -250, -60)
link(pulse, flash_boost, "A")
link(flash, flash_boost, "B")
glow_flash = node(unreal.MaterialExpressionMultiply, -50, -150)
link(glow, glow_flash, "A")
link(flash_boost, glow_flash, "B")
edge_glow = node(unreal.MaterialExpressionMultiply, 150, -100)
link(glow_flash, edge_glow, "A")
link(shape, edge_glow, "B")

lib.connect_material_property(edge_glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.connect_material_property(final_opacity, "", unreal.MaterialProperty.MP_OPACITY)

lib.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)
unreal.log("Created %s/%s" % (PACKAGE, NAME))

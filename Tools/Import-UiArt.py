"""Imports every PNG in Tools/ui_png into /Game/Devour/UI/Textures with UI texture settings.

Make the PNGs first with Tools/Key-UiArt.ps1. Run with the editor closed, from the project folder:
  UnrealEditor-Cmd.exe Devour.uproject -run=pythonscript -script="Tools/Import-UiArt.py" -unattended -nullrhi
Safe to run again: existing assets are replaced.
"""
import os
import unreal

SOURCE_DIR = os.path.normpath(os.path.join(unreal.Paths.project_dir(), "Tools", "ui_png"))
DEST = "/Game/Devour/UI/Textures"

tasks = []
for folder, _, names in os.walk(SOURCE_DIR):
    sub = os.path.relpath(folder, SOURCE_DIR)
    dest = DEST if sub == "." else DEST + "/" + sub.replace(os.sep, "/")
    for name in sorted(n for n in names if n.lower().endswith(".png")):
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(folder, name))
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tasks.append(task)

unreal.log("Importing %d files from %s" % (len(tasks), SOURCE_DIR))
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

imported = 0
for task in tasks:
    for path in task.get_editor_property("imported_object_paths"):
        texture = unreal.load_asset(path)
        if not isinstance(texture, unreal.Texture2D):
            continue
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("srgb", True)
        texture.set_editor_property("never_stream", True)
        if unreal.EditorAssetLibrary.save_loaded_asset(texture):
            imported += 1
            unreal.log("  UIART %s %dx%d" % (texture.get_name(), texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))

unreal.log("UIART imported %d of %d textures into %s" % (imported, len(tasks), DEST))

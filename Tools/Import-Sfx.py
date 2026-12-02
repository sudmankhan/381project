"""Imports every WAV in Tools/sfx_wav into /Game/Devour/Audio/SFX and sets the loop flags.

Run it with the editor closed, from the project folder:
  UnrealEditor-Cmd.exe Devour.uproject -run=pythonscript -script="Tools/Import-Sfx.py" -unattended -nullrhi
Safe to run again: existing assets are replaced.
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.project_dir()
SOURCE_DIR = os.path.normpath(os.path.join(PROJECT_DIR, "Tools", "sfx_wav"))
DEST = "/Game/Devour/Audio/SFX"

# these play for as long as something is happening, so the Sound Wave itself has to loop
LOOPS = {"A_Devour_Loop", "A_Boss_Spin", "A_Boss_Laser", "A_Amb_Lowhealth", "A_Enemy_Elite_Aura", "A_Enemy_Elite_Corpse"}

files = sorted(f for f in os.listdir(SOURCE_DIR) if f.lower().endswith(".wav"))
unreal.log("Importing %d files from %s" % (len(files), SOURCE_DIR))

tasks = []
for name in files:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SOURCE_DIR, name))
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("replace_existing_settings", True)
    task.set_editor_property("save", False)
    tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

imported = 0
for task in tasks:
    for path in task.get_editor_property("imported_object_paths"):
        asset = unreal.load_asset(path)
        if not asset:
            continue
        imported += 1
        if asset.get_name() in LOOPS:
            asset.set_editor_property("looping", True)
            unreal.log("  looping on: %s" % asset.get_name())
        unreal.EditorAssetLibrary.save_loaded_asset(asset)

unreal.log("Imported %d of %d sounds into %s" % (imported, len(files), DEST))

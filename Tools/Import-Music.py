"""Imports the music in Tools/music_src into /Game/Devour/Audio/Music as A_Music_<name>.

Name the files MainMenu, Level1, Level2, Level3, Boss1 and Boss2 (any format ffmpeg reads, ffmpeg must be on PATH).
Run it with the editor closed, from the project folder:
  UnrealEditor-Cmd.exe Devour.uproject -run=pythonscript -script="<full path to project>/Tools/Import-Music.py" -unattended -nullrhi
Safe to run again: existing assets are replaced.
"""
import os
import subprocess
import unreal

PROJECT_DIR = os.path.abspath(unreal.Paths.project_dir())
SOURCE_DIR = os.path.join(PROJECT_DIR, "Tools", "music_src")
WAV_DIR = os.path.join(PROJECT_DIR, "Saved", "music_wav")
DEST = "/Game/Devour/Audio/Music"
NAMES = {"MainMenu": "Menu", "Level1": "L1", "Level2": "L2", "Level3": "L3", "Boss1": "Boss1", "Boss2": "Boss2"}

# cuts the dead air at both ends so a track starts the moment it is asked to
TRIM = "silenceremove=start_periods=1:start_threshold=-55dB,areverse,silenceremove=start_periods=1:start_threshold=-55dB,areverse"

os.makedirs(WAV_DIR, exist_ok=True)
tasks = []
for name in sorted(os.listdir(SOURCE_DIR)):
    stem = os.path.splitext(name)[0]
    if stem not in NAMES:
        unreal.log_warning("Skipping %s, not a known track name" % name)
        continue
    wav = os.path.join(WAV_DIR, "A_Music_%s.wav" % NAMES[stem])
    subprocess.check_call(["ffmpeg", "-v", "error", "-y", "-i", os.path.join(SOURCE_DIR, name),
                           "-vn", "-af", TRIM, "-ar", "48000", "-ac", "2", "-c:a", "pcm_s16le", wav])
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", wav)
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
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
        # keeps counting at zero volume, so muting the slider doesn't end the track early
        asset.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)

unreal.log("Imported %d of %d tracks into %s" % (imported, len(tasks), DEST))

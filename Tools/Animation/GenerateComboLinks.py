"""Bake follow-through connectors at the player's actual queued-combo cut points.

Run in Unreal's Python commandlet. Writes only Animations/ComboLinks, using the
player Blueprint's current sequences and timing. No idle pose is inserted.
"""
import json
from pathlib import Path

import unreal


def ease(t):
    t = max(0.0, min(t, 1.0))
    return t*t*t*(t*(t*6.0-15.0)+10.0)


options = unreal.AnimPoseEvaluationOptions()
options.should_retarget = False
options.extract_root_motion = True
options.incorporate_root_motion_into_pose = False
pose_at = lambda anim, time: unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, time, options)
bone_at = lambda pose, name: unreal.AnimPoseExtensions.get_bone_pose(pose, name, unreal.AnimPoseSpaces.LOCAL)
player = unreal.get_default_object(unreal.load_class(None, "/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"))
forms = player.get_component_by_class(unreal.DevourFormComponent)
timings = forms.get_editor_property("form_timings")
executioner = list(forms.get_editor_property("executioner_attack_sequences"))
beast = list(forms.get_editor_property("beast_attack_sequences")) + list(forms.get_editor_property("beast_mirrored_attack_sequences"))
specs = [
    ("Executioner_3_To_1", unreal.DevourForm.EXECUTIONER, executioner, 2, 0, 0.30,
     forms.get_editor_property("executioner_attack_interval")),
    ("Beast_2_To_3", unreal.DevourForm.BEAST, beast, 1, 2, 7/30,
     forms.get_editor_property("beast_attack_interval")),
    ("Beast_4_To_1", unreal.DevourForm.BEAST, beast, 3, 0, 7/30,
     forms.get_editor_property("beast_attack_interval")),
]
output = "/Game/Devour/Animations/ComboLinks"
report = []
for name, form, sequences, from_index, to_index, duration, interval in specs:
    source, target = sequences[from_index], sequences[to_index]
    assert source.get_editor_property("skeleton") == target.get_editor_property("skeleton")
    timing = timings[form]
    fraction = timing.transition_fraction
    step_scale = timing.step_interval_scales[from_index]
    attack_rate = source.get_play_length()*fraction / max(interval*step_scale, 0.15)
    exit_time = source.get_play_length()*fraction
    target_pose = pose_at(target, 0.0)
    frames = round(duration*30)
    samples = [pose_at(source, min(exit_time + attack_rate*frame/30, source.get_play_length()))
               for frame in range(frames+1)]
    path = output + "/" + name
    sequence = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not sequence:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property("target_skeleton", source.get_editor_property("skeleton"))
        sequence = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, output, unreal.AnimSequence, factory)
    controller = sequence.controller
    controller.open_bracket("Build combo follow-through", False)
    try:
        controller.remove_all_bone_tracks(False)
        controller.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
        controller.set_number_of_frames(unreal.FrameNumber(value=frames), False)
        for bone in unreal.AnimPoseExtensions.get_bone_names(target_pose):
            if str(bone).startswith("VB "):
                continue
            finish = bone_at(target_pose, bone)
            keys = [unreal.MathLibrary.t_lerp(bone_at(sample, bone), finish, ease(frame/frames))
                    for frame, sample in enumerate(samples)]
            if str(bone) == "root":
                keys = [finish]*(frames+1)
            assert controller.add_bone_curve(bone, False)
            assert controller.set_bone_track_keys(bone, [k.translation for k in keys],
                                                 [k.rotation for k in keys], [k.scale3d for k in keys], False)
    finally:
        controller.close_bracket(False)
    sequence.set_editor_property("enable_root_motion", False)
    sequence.set_editor_property("force_root_lock", True)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sequence, False)
    assert not unreal.AnimationLibrary.get_animation_notify_events(sequence)
    # Compare both seams on every bone, rather than just the weapon hand.
    first, last = pose_at(sequence, 0.0), pose_at(sequence, sequence.get_play_length())
    for bone in unreal.AnimPoseExtensions.get_bone_names(target_pose):
        if str(bone) == "root" or str(bone).startswith("VB "):
            continue
        for a, b in [(bone_at(first, bone), bone_at(samples[0], bone)),
                     (bone_at(last, bone), bone_at(target_pose, bone))]:
            assert (a.translation-b.translation).length() < .01, (name, bone)
            q, r = a.rotation, b.rotation
            assert abs(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w) > .99999, (name, bone)
    report.append({"asset": path, "source": source.get_path_name(), "target": target.get_path_name(),
                   "exit_fraction": fraction, "duration": sequence.get_play_length()})
Path(unreal.Paths.project_saved_dir(), "Logs", "ComboLinkAssets.json").write_text(json.dumps(report, indent=2))
print("COMBO_LINKS_CREATED_AND_VERIFIED", len(report))

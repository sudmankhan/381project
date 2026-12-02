"""Run with Unreal's Python commandlet to rebuild the player's combo recoveries.

Only writes /Game/Devour/Animations/Recovery. Original attacks stay intact.
Each clip begins at its attack's final pose and eases into MM_Idle. The hammer
finisher also uses the existing authored Return2Idle motion on the upper body.
"""
import json
import math
from pathlib import Path

import unreal


OUTPUT = "/Game/Devour/Animations/Recovery"
ATTACKS = {
    "Executioner": (0.38, ["Attack_A_Med", "Attack_B_Med", "Attack_C_Med"]),
    "Beast": (0.26, ["Melee_A", "Melee_B", "Beast_Mirrored/Melee_A_Mirrored",
                     "Beast_Mirrored/Melee_B_Mirrored"]),
    "Mauler": (0.56, ["Mauler_ExecutionerLegs/Swing1_Slow_120fps_ExecutionerLegs",
                      "Mauler_ExecutionerLegs/Swing2_Slow_120fps_ExecutionerLegs",
                      "Mauler_AbilityR/Swing3_Slow_120fps_AbilityRKneel"]),
    "Bulwark": (0.42, ["Spear_A_Med", "Spear_B_Med", "Spear_C_Med"]),
}


def ease(t):
    t = max(0.0, min(t, 1.0))
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def vector_lerp(a, b, t):
    return unreal.Vector(x=a.x + (b.x - a.x) * t,
                         y=a.y + (b.y - a.y) * t,
                         z=a.z + (b.z - a.z) * t)


def quaternion_lerp(a, b, t):
    # Shortest-arc slerp, including the equivalent opposite-sign quaternion.
    av, bv = [a.x, a.y, a.z, a.w], [b.x, b.y, b.z, b.w]
    dot = sum(x * y for x, y in zip(av, bv))
    if dot < 0:
        bv, dot = [-v for v in bv], -dot
    dot = min(dot, 1.0)
    if dot > 0.9995:
        values = [x + (y - x) * t for x, y in zip(av, bv)]
    else:
        angle = math.acos(dot)
        values = [(x * math.sin((1-t)*angle) + y * math.sin(t*angle)) / math.sin(angle)
                  for x, y in zip(av, bv)]
    length = math.sqrt(sum(v*v for v in values))
    return unreal.Quat(x=values[0]/length, y=values[1]/length,
                       z=values[2]/length, w=values[3]/length)


def blend(a, b, weight):
    transform = unreal.Transform()
    transform.translation = vector_lerp(a.translation, b.translation, weight)
    transform.rotation = quaternion_lerp(a.rotation, b.rotation, weight)
    transform.scale3d = vector_lerp(a.scale3d, b.scale3d, weight)
    return transform


options = unreal.AnimPoseEvaluationOptions()
options.should_retarget = False
options.extract_root_motion = True
options.incorporate_root_motion_into_pose = False
pose_at = lambda anim, time: unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, time, options)
bone_pose = lambda pose, name: unreal.AnimPoseExtensions.get_bone_pose(pose, name, unreal.AnimPoseSpaces.LOCAL)
idle = unreal.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
idle_pose = pose_at(idle, 0.0)
authored_return = unreal.load_asset("/Game/Devour/Animations/Swing3_Return2Idle_120fps")
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
report = []

for form, (duration, attacks) in ATTACKS.items():
    for step, attack_path in enumerate(attacks, 1):
        source = unreal.load_asset("/Game/Devour/Animations/" + attack_path)
        assert source and source.get_editor_property("skeleton") == idle.get_editor_property("skeleton"), attack_path
        source_pose = pose_at(source, source.get_play_length())
        name = f"{form}_Return_{step}"
        path = OUTPUT + "/" + name
        sequence = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
        if not sequence:
            factory = unreal.AnimSequenceFactory()
            factory.set_editor_property("target_skeleton", source.get_editor_property("skeleton"))
            sequence = asset_tools.create_asset(name, OUTPUT, unreal.AnimSequence, factory)
        assert sequence
        clip_duration = 0.78 if form == "Mauler" and step == 3 else duration
        # Match the factory's 30 Hz compression rate; odd 60 Hz frame counts
        # cannot be resampled to that rate without fractional terminal frames.
        frames = round(clip_duration * 30)
        controller = sequence.controller
        controller.open_bracket("Build attack return", False)
        try:
            controller.remove_all_bone_tracks(False)
            controller.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
            controller.set_number_of_frames(unreal.FrameNumber(value=frames), False)
            authored_poses = [pose_at(authored_return, authored_return.get_play_length()*i/frames)
                              for i in range(frames+1)] if form == "Mauler" and step == 3 else None
            for bone in unreal.AnimPoseExtensions.get_bone_names(source_pose):
                bone_name = str(bone)
                if bone_name.startswith("VB "):
                    continue
                start, finish = bone_pose(source_pose, bone), bone_pose(idle_pose, bone)
                positions, rotations, scales = [], [], []
                for frame in range(frames+1):
                    t = frame / frames
                    transform = blend(start, finish, ease(t))
                    if authored_poses and bone_name.startswith(("spine", "clavicle", "upperarm", "lowerarm",
                                                                 "hand", "thumb", "index", "middle", "ring",
                                                                 "pinky", "neck", "head")):
                        weight = ease(t / 0.2) * (1.0 - ease((t - 0.65) / 0.35))
                        transform = blend(transform, bone_pose(authored_poses[frame], bone), weight)
                    if bone_name == "root":
                        transform = finish
                    positions.append(transform.translation)
                    rotations.append(transform.rotation)
                    scales.append(transform.scale3d)
                assert controller.add_bone_curve(bone, False), bone_name
                assert controller.set_bone_track_keys(bone, positions, rotations, scales, False), bone_name
        finally:
            controller.close_bracket(False)
        sequence.set_editor_property("enable_root_motion", False)
        sequence.set_editor_property("force_root_lock", True)
        assert unreal.EditorAssetLibrary.save_loaded_asset(sequence, False)
        assert not unreal.AnimationLibrary.get_animation_notify_events(sequence), "Recovery must not contain damage notifies"
        report.append({"asset": path, "attack": attack_path, "duration": sequence.get_play_length()})

report_path = Path(unreal.Paths.project_saved_dir()) / "Logs" / "AttackRecoveryAssets.json"
report_path.write_text(json.dumps(report, indent=2))
print("ATTACK_RECOVERIES_CREATED", len(report))

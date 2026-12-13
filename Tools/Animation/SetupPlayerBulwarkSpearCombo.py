"""Retarget the pack's low/mid thrusts and configure only the player's Bulwark combo.

Use -BulwarkComboPrepareOnly to create/validate assets without changing the player.
"""
import json
from pathlib import Path
import unreal

ROOT = '/Game/Devour/Animations/BulwarkSpearCombo'
BP = '/Game/Devour/Blueprints/BP_DevourCharacter'
SOURCE_FOLDER = '/Game/SpearAnimationsV2/Animations/Character/1Hand/Pose03/'
NAMES = ['A_1H_03_Thrust_Low', 'A_1H_03_Thrust_Mid']
PREPARE_ONLY = '-BulwarkComboPrepareOnly' in unreal.SystemLibrary.get_command_line()
tools = unreal.AssetToolsHelpers.get_asset_tools()

def sync_foot_ik(clip):
    """Keep the mannequin foot IK goals on the authored FK feet each frame.

    FK retargeting does not populate the disconnected UE5 IK bone hierarchy.
    Leaving those tracks at reference pose lets CR_Mannequin_FootIK pin feet.
    """
    options = unreal.AnimPoseEvaluationOptions()
    options.should_retarget = False
    options.extract_root_motion = True
    options.incorporate_root_motion_into_pose = False
    frames = unreal.AnimationLibrary.get_num_frames(clip)
    poses = [unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, clip.get_play_length()*i/frames, options)
             for i in range(frames+1)]
    def world(pose, bone):
        return unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
    controller = clip.controller
    controller.open_bracket('Match foot IK targets to animated feet', False)
    try:
        for side in ['l','r']:
            goal = 'ik_foot_'+side
            keys = [unreal.MathLibrary.make_relative_transform(world(pose,'foot_'+side),world(pose,'ik_foot_root'))
                    for pose in poses]
            controller.remove_bone_track(goal, False)
            controller.add_bone_curve(goal, False)
            assert controller.set_bone_track_keys(goal,[k.translation for k in keys],
                                                  [k.rotation for k in keys],[k.scale3d for k in keys],False)
    finally:
        controller.close_bracket(False)
    save(clip)
    maximum_error = 0.
    interpolated_error = 0.
    travels = {}
    for side in ['l','r']:
        positions = []
        for index in range(frames+1):
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip,clip.get_play_length()*index/frames,options)
            foot, goal = world(pose,'foot_'+side),world(pose,'ik_foot_'+side)
            maximum_error = max(maximum_error,(foot.translation-goal.translation).length())
            positions.append(goal.translation)
        travels[side] = max((p-positions[0]).length() for p in positions)
        # A linearly interpolated IK position differs slightly from the end of
        # a rotating FK chain between authored samples; verify the full motion too.
        for index in range(121):
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip,clip.get_play_length()*index/120,options)
            interpolated_error=max(interpolated_error,(world(pose,'foot_'+side).translation-world(pose,'ik_foot_'+side).translation).length())
    assert maximum_error < .2, (clip.get_path_name(), maximum_error)
    assert interpolated_error < 3., (clip.get_path_name(),interpolated_error)
    return {'asset':clip.get_path_name(),'maximum_keyframe_foot_ik_error_cm':maximum_error,
            'maximum_interpolated_error_cm':interpolated_error,'ik_foot_travel_cm':travels}

def load(path):
    obj = unreal.load_asset(path)
    assert obj, path
    return obj

def save(obj):
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, False), obj.get_path_name()

def asset(name, cls, factory, folder=ROOT):
    path = folder + '/' + name
    return load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)

if '-BulwarkFootIKRepairOnly' in unreal.SystemLibrary.get_command_line():
    repaired = [sync_foot_ik(load(ROOT+'/'+name)) for name in
                ['Bulwark_'+n for n in NAMES]+['Bulwark_Thrust_Low_Return','Bulwark_Thrust_Mid_Return']]
    Path(unreal.Paths.project_saved_dir(),'Logs','BulwarkFootIKRepair.json').write_text(json.dumps(repaired,indent=2))
    unreal.log('BULWARK_FOOT_IK_REPAIRED '+json.dumps(repaired))
    raise SystemExit(0)

source_mesh = load('/Game/SpearAnimationsV2/Mannequin/Character/Mesh/SK_Mannequin')
target_mesh = load('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
target_skeleton = target_mesh.get_editor_property('skeleton')
rigs = []
for name, mesh in [('IK_SpearPack', source_mesh), ('IK_PlayerMannequin', target_mesh)]:
    rig = asset(name, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory(), ROOT+'/Retargeting')
    ctl = unreal.IKRigController.get_controller(rig)
    assert ctl.set_skeletal_mesh(mesh)
    for chain in list(ctl.get_retarget_chains()):
        ctl.remove_retarget_chain(chain.chain_name)
    assert ctl.apply_auto_generated_retarget_definition()
    save(rig)
    rigs.append(rig)

rtg = asset('RTG_SpearPack_Player', unreal.IKRetargeter, unreal.IKRetargetFactory(), ROOT+'/Retargeting')
ctl = unreal.IKRetargeterController.get_controller(rtg)
for mode, rig, mesh in [(unreal.RetargetSourceOrTarget.SOURCE, rigs[0], source_mesh),
                        (unreal.RetargetSourceOrTarget.TARGET, rigs[1], target_mesh)]:
    ctl.set_ik_rig(mode, rig)
    ctl.set_preview_mesh(mode, mesh)
    ctl.reset_retarget_pose(ctl.get_current_retarget_pose_name(mode), [], mode)
ctl.remove_all_ops()
ctl.add_default_ops()
ctl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
for index in range(ctl.get_num_retarget_ops()):
    name = str(ctl.get_op_name(index)).lower()
    if 'run ik rig' in name or 'root motion' in name:
        ctl.set_retarget_op_enabled(index, False)
save(rtg)

inputs = unreal.IKRetargetBatchOperationInputs()
inputs.assets_to_retarget = [unreal.EditorAssetLibrary.find_asset_data(load(SOURCE_FOLDER+n).get_path_name()) for n in NAMES]
inputs.source_mesh = source_mesh
inputs.target_mesh = target_mesh
inputs.ik_retarget_asset = rtg
inputs.target_path = ROOT
inputs.prefix = 'Bulwark_'
inputs.include_referenced_assets = False
inputs.overwrite_existing_files = True
assert len(unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)) == 2
attacks = [load(ROOT+'/Bulwark_'+n) for n in NAMES]

options = unreal.AnimPoseEvaluationOptions()
options.should_retarget = False
options.extract_root_motion = True
options.incorporate_root_motion_into_pose = False
def pose_at(anim, time):
    return unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, time, options)
def local(pose, bone):
    return unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
def position(pose, bone):
    return unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
def ease(t):
    t = max(0., min(1., t))
    return t*t*t*(t*(t*6.-15.)+10.)

idle = load('/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle')
idle_pose = pose_at(idle, 0.)
returns, hit_fractions, clip_report = [], [], []
for index, attack in enumerate(attacks):
    assert attack.get_editor_property('skeleton') == target_skeleton
    attack.set_editor_property('enable_root_motion', False)
    attack.set_editor_property('force_root_lock', True)
    save(attack)
    sync_foot_ik(attack)
    samples = [pose_at(attack, attack.get_play_length()*i/120) for i in range(121)]
    # The pack faces +Y in skeleton space. Hit when the thrust reaches its target,
    # before its brief fully-extended hold and subsequent retraction.
    reach = [(position(p, 'hand_r')-position(p, 'pelvis')).y for p in samples]
    threshold = min(reach)+(max(reach)-min(reach))*.95
    impact = next(i for i, v in enumerate(reach) if v >= threshold)
    hit_fractions.append(impact/120)
    hand_motion = max((position(p, 'hand_r')-position(samples[0], 'hand_r')).length() for p in samples)
    assert hand_motion > 30., 'Retarget produced static/invalid motion'
    assert all(110. < position(p, 'head').z < 230. for p in samples), 'Invalid player posture/scale'
    assert all(position(p, 'root').length() < 1. for p in samples), 'Unwanted root translation'
    # Fresh returns begin at these new attacks' actual last poses. Keep the
    # existing recovery system, without reusing the old three spear returns.
    name = 'Bulwark_Thrust_'+('Low' if index == 0 else 'Mid')+'_Return'
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property('target_skeleton', target_skeleton)
    recovery = asset(name, unreal.AnimSequence, factory)
    start_pose = samples[-1]
    frames = 10
    controller = recovery.controller
    controller.open_bracket('Build new Bulwark thrust return', False)
    try:
        controller.remove_all_bone_tracks(False)
        controller.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
        controller.set_number_of_frames(unreal.FrameNumber(value=frames), False)
        for bone in unreal.AnimPoseExtensions.get_bone_names(start_pose):
            if str(bone).startswith('VB '):
                continue
            start, finish = local(start_pose, bone), local(idle_pose, bone)
            keys = [unreal.MathLibrary.t_lerp(start, finish, ease(i/frames)) for i in range(frames+1)]
            if str(bone) == 'root':
                keys = [finish]*(frames+1)
            assert controller.add_bone_curve(bone, False)
            assert controller.set_bone_track_keys(bone, [k.translation for k in keys], [k.rotation for k in keys], [k.scale3d for k in keys], False)
    finally:
        controller.close_bracket(False)
    recovery.set_editor_property('enable_root_motion', False)
    recovery.set_editor_property('force_root_lock', True)
    save(recovery)
    sync_foot_ik(recovery)
    assert not unreal.AnimationLibrary.get_animation_notify_events(recovery)
    for bone in ['pelvis','spine_01','spine_03','upperarm_r','hand_r','foot_l','foot_r']:
        a, b = local(pose_at(recovery, 0.), bone), local(start_pose, bone)
        assert (a.translation-b.translation).length() < .05
        q, r = a.rotation, b.rotation
        assert abs(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w) > .9999
    returns.append(recovery)
    clip_report.append({'attack': attack.get_path_name(), 'duration': attack.get_play_length(),
                        'hit_fraction': impact/120, 'hand_travel_cm': hand_motion, 'recovery': recovery.get_path_name()})

report = {'clips': clip_report, 'interval': .70, 'transition_fraction': .84, 'step_interval_scales': [1., 1.06]}
Path(unreal.Paths.project_saved_dir(),'Logs','PlayerBulwarkSpearCombo.json').write_text(json.dumps(report, indent=2))
unreal.log('PLAYER_BULWARK_COMBO_PREPARED '+json.dumps(report))
if PREPARE_ONLY:
    raise SystemExit(0)

bp = load(BP)
player = unreal.get_default_object(bp.generated_class())
forms = player.get_component_by_class(unreal.DevourFormComponent)
# Snapshot unrelated form settings to catch accidental collateral changes.
preserved = {p: forms.get_editor_property(p).export_text() if hasattr(forms.get_editor_property(p),'export_text') else str(forms.get_editor_property(p))
             for p in ['forms','executioner_attack_sequences','beast_attack_sequences','beast_mirrored_attack_sequences','mauler_attack_sequences']}
forms.set_editor_property('bulwark_attack_sequences', attacks)
forms.set_editor_property('bulwark_hit_fractions', hit_fractions)
forms.set_editor_property('bulwark_attack_interval', .70)
forms.set_editor_property('bulwark_blend_time', .10)
timings = forms.get_editor_property('form_timings')
timing = timings[unreal.DevourForm.BULWARK]
timing.transition_fraction = .84
timing.step_interval_scales = [1.,1.06]
timings[unreal.DevourForm.BULWARK] = timing
forms.set_editor_property('form_timings', timings)
recoveries = forms.get_editor_property('combo_recoveries')
recovery_settings = recoveries[unreal.DevourForm.BULWARK]
recovery_settings.sequences = returns
recoveries[unreal.DevourForm.BULWARK] = recovery_settings
forms.set_editor_property('combo_recoveries', recoveries)
links = forms.get_editor_property('combo_links')
if unreal.DevourForm.BULWARK in links:
    del links[unreal.DevourForm.BULWARK]
    forms.set_editor_property('combo_links', links)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)
current = unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.DevourFormComponent)
assert list(current.get_editor_property('bulwark_attack_sequences')) == attacks
for p, value in preserved.items():
    prop = current.get_editor_property(p)
    assert (prop.export_text() if hasattr(prop,'export_text') else str(prop)) == value, p
unreal.log('PLAYER_BULWARK_COMBO_APPLIED')

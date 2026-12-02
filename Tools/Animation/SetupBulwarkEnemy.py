"""Set up BulwarkEnemy with the imported skeletal Spear and SpearSocket.

The import is in centimetres at 100x character scale and has a custom rig. Keep
the source assets/socket untouched; build a retarget rig and enemy clips here.
"""
import json
from pathlib import Path
import unreal

ROOT = '/Game/Devour/Enemies/Bulwark'
PREPARE_ONLY = '-BulwarkPrepareOnly' in unreal.SystemLibrary.get_command_line()
if PREPARE_ONLY:
    ROOT += '/PoseFixPreview'
IMPORT = '/Game/Fab/Armored_Guard_Knight_Rig/scene/SkeletalMeshes'
BP_PATH = '/Game/Devour/Blueprints/Enemies/BP_Enemy_Bulwark'
tools = unreal.AssetToolsHelpers.get_asset_tools()

def load(path):
    obj = unreal.load_asset(path)
    assert obj, path
    return obj

def save(obj):
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, False), obj.get_path_name()

def asset(name, cls, factory, folder):
    path = folder+'/'+name
    return load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)

body = load(IMPORT+'/BulwarkEnemy')
spear_mesh = load(IMPORT+'/Spear')
assert body.find_socket('SpearSocket'), 'Save SpearSocket before running setup'
source_mesh = load('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
source_rig = asset('IK_BulwarkSource', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory(), ROOT+'/Retargeting')
source_ctl = unreal.IKRigController.get_controller(source_rig)
assert source_ctl.set_skeletal_mesh(source_mesh)
assert source_ctl.apply_auto_generated_retarget_definition()
save(source_rig)
target_rig = asset('IK_BulwarkGuard', unreal.IKRigDefinition, unreal.IKRigDefinitionFactory(), ROOT+'/Retargeting')
target_ctl = unreal.IKRigController.get_controller(target_rig)
assert target_ctl.set_skeletal_mesh(body)
assert target_ctl.set_retarget_root('Pelvis_76')
for chain in list(target_ctl.get_retarget_chains()):
    target_ctl.remove_retarget_chain(chain.chain_name)

# Match source chain names explicitly. The import has helper bones between the
# upper/lower limbs and different names for metacarpals, so fuzzy naming fails.
mapping = {
    'spine_01': ('Spine_55', 'Torso_54'),
    'neck_01': ('Neck_1', 'Head_0'),
    'head': ('Head_0', 'Head_0'),
    'clavicle_l': ('Shoulder_L_26', 'Shoulder_L_26'),
    'clavicle_r': ('Shoulder_R_51', 'Shoulder_R_51'),
    'upperarm_l': ('Upperarm_L_25', 'Hand_L_22'),
    'upperarm_r': ('Upperarm_R_50', 'Hand_R_47'),
    'thigh_l': ('Thigh_L_60', 'Foot_L_56'),
    'thigh_r': ('Thigh_R_66', 'Foot_R_62'),
}
for side, suffix in [('l', 'L'), ('r', 'R')]:
    numbers = {'l': [(21,20,18), (5,4,2), (9,8,6), (13,12,10), (17,16,14)],
               'r': [(46,45,43), (30,29,27), (34,33,31), (38,37,35), (42,41,39)]}[side]
    for (source, target_base, target_first, target_last), (base, first, last) in zip([
        ('thumb','Thumbbase','Thumb1','Thumb3'), ('index','IndexFinger-Base','IndexFinger1','IndexFinger3'),
        ('middle','MiddleFinger-Base','MiddleFinger1','MiddleFinger3'), ('ring','SubPinky-Base','SubPinky1','SubPinky3'),
        ('pinky','Pinkybase','Pinky1','Pinky3')], numbers):
        mapping[f'{source}_metacarpal_{side}'] = (f'{target_base}_{suffix}_{base}', f'{target_base}_{suffix}_{base}')
        mapping[f'{source}_01_{side}'] = (f'{target_first}_{suffix}_{first}', f'{target_last}_{suffix}_{last}')
chains = []
for chain in source_ctl.get_retarget_chains():
    source_start = str(source_ctl.get_retarget_chain_start_bone(chain.chain_name))
    if source_start not in mapping:
        continue
    start, end = mapping[source_start]
    target_ctl.add_retarget_chain(chain.chain_name, start, end, 'None')
    chains.append({'chain': str(chain.chain_name), 'start': start, 'end': end})
assert len(chains) >= 8, chains
save(target_rig)

retarget = asset('RTG_Mannequin_BulwarkGuard', unreal.IKRetargeter, unreal.IKRetargetFactory(), ROOT+'/Retargeting')
ctl = unreal.IKRetargeterController.get_controller(retarget)
ctl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
ctl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
ctl.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, source_mesh)
ctl.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, body)
ctl.remove_all_ops()
ctl.add_default_ops()
ctl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
for index in range(ctl.get_num_retarget_ops()):
    name = str(ctl.get_op_name(index)).lower()
    if 'ik chain' in name or 'ik solve' in name or 'run ik rig' in name or 'root motion' in name:
        ctl.set_retarget_op_enabled(index, False)
# Calibrate neutral animation on each rig to its own authored idle. Automatic
# A-pose alignment bends this custom torso and mismatches its helper bones.
target_reference = unreal.AnimPoseExtensions.get_reference_pose(body.get_editor_property('skeleton'))
calibration_options=unreal.AnimPoseEvaluationOptions()
calibration_options.should_retarget=False
for mode,rig_mesh,clip_path,pelvis in [
    (unreal.RetargetSourceOrTarget.SOURCE,source_mesh,'/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle','pelvis'),
    (unreal.RetargetSourceOrTarget.TARGET,body,IMPORT+'/scene_Anim','Pelvis_76')]:
    reference=unreal.AnimPoseExtensions.get_reference_pose(rig_mesh.get_editor_property('skeleton'))
    posed=unreal.AnimPoseExtensions.get_anim_pose_at_time(load(clip_path),0.,calibration_options)
    ctl.reset_retarget_pose(ctl.get_current_retarget_pose_name(mode),[],mode)
    for bone in unreal.AnimPoseExtensions.get_bone_names(reference):
        if str(bone).startswith('VB '): continue
        r=unreal.AnimPoseExtensions.get_bone_pose(reference,bone,unreal.AnimPoseSpaces.LOCAL)
        p=unreal.AnimPoseExtensions.get_bone_pose(posed,bone,unreal.AnimPoseSpaces.LOCAL)
        delta=unreal.MathLibrary.make_relative_transform(p,r).rotation
        ctl.set_rotation_offset_for_retarget_pose_bone(bone,delta,mode)
    if mode==unreal.RetargetSourceOrTarget.SOURCE:
        r=unreal.AnimPoseExtensions.get_bone_pose(reference,pelvis,unreal.AnimPoseSpaces.WORLD).translation
        p=unreal.AnimPoseExtensions.get_bone_pose(posed,pelvis,unreal.AnimPoseSpaces.WORLD).translation
        ctl.set_root_offset_in_retarget_pose(p-r,mode)
save(retarget)
sources = ['/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle',
           '/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd',
           '/Game/Devour/Animations/Spear_A_Med_InPlace']
inputs = unreal.IKRetargetBatchOperationInputs()
inputs.assets_to_retarget = [unreal.EditorAssetLibrary.find_asset_data(load(p).get_path_name()) for p in sources]
inputs.source_mesh = source_mesh
inputs.target_mesh = body
inputs.ik_retarget_asset = retarget
inputs.prefix = 'Bulwark_'
inputs.target_path = ROOT+'/Animations'
inputs.include_referenced_assets = False
inputs.overwrite_existing_files = True
outputs = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
assert len(outputs) == 3
for data in outputs:
    clip = data.get_asset()
    # This skeleton has its pelvis as the root. Root-locking would lock the hips.
    clip.set_editor_property('enable_root_motion', False)
    clip.set_editor_property('force_root_lock', False)
    save(clip)

idle = load(ROOT+'/Animations/Bulwark_MM_Idle')
move = load(ROOT+'/Animations/Bulwark_MF_Unarmed_Walk_Fwd')
raw_attack = load(ROOT+'/Animations/Bulwark_Spear_A_Med_InPlace')
options = unreal.AnimPoseEvaluationOptions()
options.should_retarget = False
options.extract_root_motion = False
pose_at = lambda anim, t: unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, t, options)
bone_at = lambda pose, b: unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.LOCAL)

# The pack includes an idle authored on this exact rig. Normalize the scene's
# vertical placement and turn its facing to match the other enemy clips.
native_idle = load(IMPORT+'/scene_Anim')
native_factory = unreal.AnimSequenceFactory()
native_factory.set_editor_property('target_skeleton',body.get_editor_property('skeleton'))
idle = asset('Bulwark_Guard_Idle',unreal.AnimSequence,native_factory,ROOT+'/Animations')
native_frames = round(native_idle.get_play_length()*30)
native_first = pose_at(native_idle,0.)
native_offset = bone_at(target_reference,'Pelvis_76').translation-bone_at(native_first,'Pelvis_76').translation
turn = unreal.Quat()
native_bones = [b for b in unreal.AnimPoseExtensions.get_bone_names(target_reference) if not str(b).startswith('VB ')]
controller = idle.controller
controller.open_bracket('Use the guard rig native idle',False)
try:
    controller.remove_all_bone_tracks(False)
    controller.set_frame_rate(unreal.FrameRate(numerator=30,denominator=1),False)
    controller.set_number_of_frames(unreal.FrameNumber(value=native_frames),False)
    native_poses = [pose_at(native_idle,native_idle.get_play_length()*i/native_frames) for i in range(native_frames+1)]
    for bone in native_bones:
        keys = [bone_at(p,bone) for p in native_poses]
        if str(bone)=='Pelvis_76':
            for key in keys:
                key.translation = turn.rotate_vector(key.translation+native_offset)
                key.rotation = turn*key.rotation
        assert controller.add_bone_curve(bone,False)
        assert controller.set_bone_track_keys(bone,[k.translation for k in keys],[k.rotation for k in keys],[k.scale3d for k in keys],False)
finally:
    controller.close_bracket(False)
save(idle)
idle_pose, first_pose, last_pose = pose_at(idle, 0), pose_at(raw_attack, 0), pose_at(raw_attack, raw_attack.get_play_length())
bones = [b for b in unreal.AnimPoseExtensions.get_bone_names(idle_pose) if not str(b).startswith('VB ')]
hand_samples = []
for frame in range(49):
    t = raw_attack.get_play_length()*frame/48
    p = pose_at(raw_attack, t)
    hand = unreal.AnimPoseExtensions.get_bone_pose(p, 'Hand_R_47', unreal.AnimPoseSpaces.WORLD).translation
    hand_samples.append((t, hand))
peak = max(range(1,48), key=lambda i: (hand_samples[i+1][1]-hand_samples[i-1][1]).length())
impact_time = hand_samples[peak][0]
contact = .7/(.7+.8)
def ease(t):
    t = max(0., min(1., t))
    return t*t*t*(t*(t*6.-15.)+10.)
def sample(t):
    if t < .12: return idle_pose, first_pose, ease(t/.12)
    if t < contact:
        p = pose_at(raw_attack, impact_time*(t-.12)/(contact-.12))
        return p,p,0.
    if t < .82:
        p = pose_at(raw_attack, impact_time+(raw_attack.get_play_length()-impact_time)*(t-contact)/(.82-contact))
        return p,p,0.
    return last_pose, idle_pose, ease((t-.82)/.18)
factory = unreal.AnimSequenceFactory()
factory.set_editor_property('target_skeleton', body.get_editor_property('skeleton'))
attack = asset('Bulwark_Spear_Thrust', unreal.AnimSequence, factory, ROOT+'/Animations')
controller = attack.controller
controller.open_bracket('Bake Bulwark spear thrust and recovery', False)
try:
    controller.remove_all_bone_tracks(False)
    controller.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
    controller.set_number_of_frames(unreal.FrameNumber(value=45), False)
    poses = [sample(frame/45) for frame in range(46)]
    for bone in bones:
        keys = [unreal.MathLibrary.t_lerp(bone_at(a,bone), bone_at(b,bone), alpha) for a,b,alpha in poses]
        assert controller.add_bone_curve(bone, False)
        assert controller.set_bone_track_keys(bone, [k.translation for k in keys], [k.rotation for k in keys], [k.scale3d for k in keys], False)
finally:
    controller.close_bracket(False)
save(attack)

# With the pelvis as root, the source walk's travel ends up in its bone track.
# Remove that travel so AI/capsule movement drives position, without freezing
# the pelvis sway or the legs as a generic Force Root Lock would do.
walk_source = move
walk_frames = round(walk_source.get_play_length()*30)
root_start = bone_at(pose_at(walk_source,0.), 'Pelvis_76').translation
root_end = bone_at(pose_at(walk_source,walk_source.get_play_length()), 'Pelvis_76').translation
travel = unreal.Vector(x=root_end.x-root_start.x, y=root_end.y-root_start.y, z=0.)
move = asset('Bulwark_Walk_InPlace', unreal.AnimSequence, factory, ROOT+'/Animations')
controller = move.controller
controller.open_bracket('Remove linear travel from Bulwark locomotion', False)
try:
    controller.remove_all_bone_tracks(False)
    controller.set_frame_rate(unreal.FrameRate(numerator=30,denominator=1),False)
    controller.set_number_of_frames(unreal.FrameNumber(value=walk_frames),False)
    poses = [pose_at(walk_source,walk_source.get_play_length()*i/walk_frames) for i in range(walk_frames+1)]
    for bone in bones:
        keys = [bone_at(p,bone) for p in poses]
        if str(bone) == 'Pelvis_76':
            for i,key in enumerate(keys):
                key.translation = key.translation-travel*(i/walk_frames)
        assert controller.add_bone_curve(bone,False)
        assert controller.set_bone_track_keys(bone,[k.translation for k in keys],[k.rotation for k in keys],[k.scale3d for k in keys],False)
finally:
    controller.close_bracket(False)
save(move)
move_speed = travel.length()*.01/walk_source.get_play_length()

if PREPARE_ONLY:
    print('BULWARK_POSTURE_PREVIEW_READY',ROOT)
    raise SystemExit(0)

bp = load(BP_PATH)
subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
library = unreal.SubobjectDataBlueprintFunctionLibrary
handles = subsystem.k2_gather_subobject_data_for_blueprint(bp)
mesh_handle = next(h for h in handles if isinstance(library.get_object_for_blueprint(library.get_data(h),bp), unreal.SkeletalMeshComponent)
                   and library.get_object_for_blueprint(library.get_data(h),bp).get_name() == 'CharacterMesh0')
mesh = library.get_object_for_blueprint(library.get_data(mesh_handle), bp)
mesh.set_skeletal_mesh_asset(body)
mesh.set_editor_property('override_materials', [])
mesh.set_editor_property('relative_location', unreal.Vector(x=0., y=0., z=-96.))
mesh.set_editor_property('relative_rotation', unreal.Rotator(pitch=0., yaw=-90., roll=0.))
mesh.set_editor_property('relative_scale3d', unreal.Vector(x=.01, y=.01, z=.01))
mesh.set_editor_property('physics_asset_override', load(IMPORT+'/Object_6_PhysicsAsset'))
mesh.set_editor_property('animation_mode', unreal.AnimationMode.ANIMATION_SINGLE_NODE)
mesh.set_editor_property('anim_class', None)

def attachment(name, skeletal_mesh, socket='None', follow=False):
    handle = None
    for h in handles:
        obj = library.get_object_for_blueprint(library.get_data(h), bp)
        if isinstance(obj, unreal.DevourEnemySkeletalAttachmentComponent) and obj.get_name().startswith(name):
            handle = h
    if not handle:
        params = unreal.AddNewSubobjectParams(parent_handle=mesh_handle, new_class=unreal.DevourEnemySkeletalAttachmentComponent, blueprint_context=bp)
        handle, reason = subsystem.add_new_subobject(params)
        assert library.is_handle_valid(handle), str(reason)
        assert subsystem.rename_subobject(handle, name)
    component = library.get_object_for_blueprint(library.get_data(handle), bp)
    component.set_skeletal_mesh_asset(skeletal_mesh)
    component.set_editor_property('attachment_socket', socket)
    component.set_editor_property('follow_parent_pose', follow)
    component.set_editor_property('relative_location', unreal.Vector(x=0., y=0., z=0.))
    component.set_editor_property('relative_rotation', unreal.Rotator(pitch=0., yaw=0., roll=0.))
    component.set_editor_property('relative_scale3d', unreal.Vector(x=1., y=1., z=1.))
    return component

attachment('BulwarkSpear', spear_mesh, 'SpearSocket')
attachment('BulwarkArmor', load(IMPORT+'/Object_7'), follow=True)
cdo = unreal.get_default_object(bp.generated_class())
cdo.set_editor_property('granted_form', unreal.DevourForm.BULWARK)
anim_set = cdo.get_editor_property('anim_set')
anim_set.idle = idle
anim_set.move = move
anim_set.move_reference_speed = move_speed
anim_set.attacks = [attack]
anim_set.death = None
cdo.set_editor_property('anim_set', anim_set)
cdo.set_editor_property('hit_react_light', None)
cdo.set_editor_property('hit_react_heavy', None)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)
report = {'blueprint': BP_PATH, 'body': body.get_path_name(), 'spear': spear_mesh.get_path_name(), 'socket': 'SpearSocket', 'scale': .01, 'move_speed': move_speed,
          'chains': chains, 'attack': attack.get_path_name(), 'impact_time': impact_time, 'poses': []}
for clip in [idle,move,attack]:
    assert clip.get_editor_property('skeleton') == body.get_editor_property('skeleton')
    for t in [0.,clip.get_play_length()*.5,clip.get_play_length()]:
        pose = pose_at(clip,t)
        head = unreal.AnimPoseExtensions.get_bone_pose(pose,'Head_0',unreal.AnimPoseSpaces.WORLD).translation
        report['poses'].append({'clip':clip.get_name(), 'time':t, 'head':[head.x*.01,head.y*.01,head.z*.01]})
        assert 100. < head.z*.01 < 250., (clip.get_name(), t, head)
Path(unreal.Paths.project_saved_dir(),'Logs','BulwarkEnemySetup.json').write_text(json.dumps(report,indent=2))
print('BULWARK_ENEMY_SETUP_VERIFIED')

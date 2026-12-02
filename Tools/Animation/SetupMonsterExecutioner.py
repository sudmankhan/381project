"""Configure the Executioner enemy with Monster, its authored socket, and sword.

Run in Unreal's Python commandlet. The source Monster mesh, socket, and materials
are read-only; retargeted animation assets live under Devour/Enemies/Executioner.
"""
import json
from pathlib import Path
import unreal

ROOT = '/Game/Devour/Enemies/Executioner'
MESH = '/Game/Monster/Mesh/SKM_Monster'
SWORD = '/Game/Monster/Mesh/SM_Monster_Sword'
BLUEPRINT = '/Game/Devour/Blueprints/Enemies/BP_Enemy_Executioner'
SOCKET = 'SwordSocket'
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

mesh = load(MESH)
source_mesh = load('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
source_attack = load('/Game/Devour/Animations/Attack_A_Med')
idle = load('/Game/Monster/Demo/Animations/AS_Idle_Monster')
move = load('/Game/Monster/Demo/Animations/AS_Run_Monster')
assert idle.get_editor_property('skeleton') == mesh.get_editor_property('skeleton')
assert move.get_editor_property('skeleton') == mesh.get_editor_property('skeleton')

def rig(name, skeletal_mesh):
    result = asset(name, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory(), ROOT+'/Retargeting')
    ctl = unreal.IKRigController.get_controller(result)
    assert ctl.set_skeletal_mesh(skeletal_mesh)
    assert ctl.apply_auto_generated_retarget_definition(), name
    ctl.apply_auto_fbik()
    save(result)
    return result

source_rig = rig('IK_ExecutionerSource', source_mesh)
target_rig = rig('IK_MonsterExecutioner', mesh)
retargeter = asset('RTG_Executioner_Monster', unreal.IKRetargeter, unreal.IKRetargetFactory(), ROOT+'/Retargeting')
ctl = unreal.IKRetargeterController.get_controller(retargeter)
ctl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
ctl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
ctl.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, source_mesh)
ctl.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, mesh)
ctl.add_default_ops()
ctl.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
ctl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
save(retargeter)
inputs = unreal.IKRetargetBatchOperationInputs()
inputs.assets_to_retarget = [unreal.EditorAssetLibrary.find_asset_data(source_attack.get_path_name())]
inputs.source_mesh = source_mesh
inputs.target_mesh = mesh
inputs.ik_retarget_asset = retargeter
inputs.target_path = ROOT+'/Animations'
inputs.prefix = 'Monster_'
inputs.include_referenced_assets = False
inputs.overwrite_existing_files = True
result = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
assert len(result) == 1
raw_attack = result[0].get_asset()
save(raw_attack)

options = unreal.AnimPoseEvaluationOptions()
options.should_retarget = False
options.extract_root_motion = False
pose_at = lambda anim, t: unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, t, options)
bone_at = lambda pose, b: unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.LOCAL)
idle_pose = pose_at(idle, 0.)
first_pose = pose_at(raw_attack, 0.)
last_pose = pose_at(raw_attack, raw_attack.get_play_length())
bones = [b for b in unreal.AnimPoseExtensions.get_bone_names(idle_pose) if not str(b).startswith('VB ')]

# Place the fastest part of the sword hand sweep at the existing Executioner
# hit time, then recover to the Monster's own idle pose.
samples = []
for frame in range(49):
    t = raw_attack.get_play_length()*frame/48
    pose = pose_at(raw_attack, t)
    hand = unreal.AnimPoseExtensions.get_bone_pose(pose, 'hand_r', unreal.AnimPoseSpaces.WORLD).translation
    samples.append((t, hand))
speeds = [(i, (samples[i+1][1]-samples[i-1][1]).length()) for i in range(1, 48)]
peak = max(speeds, key=lambda x: x[1])[0]
impact_time = samples[peak][0]
contact_fraction = (.7*1.5)/(.7*1.5 + .8*1.2)

def ease(x):
    x = max(0., min(1., x))
    return x*x*x*(x*(x*6.-15.)+10.)

def attack_pose(t):
    if t < .12:
        return idle_pose, first_pose, ease(t/.12)
    if t < contact_fraction:
        p = pose_at(raw_attack, impact_time*(t-.12)/(contact_fraction-.12))
        return p, p, 0.
    if t < .82:
        p = pose_at(raw_attack, impact_time + (raw_attack.get_play_length()-impact_time)*(t-contact_fraction)/(.82-contact_fraction))
        return p, p, 0.
    return last_pose, idle_pose, ease((t-.82)/.18)

factory = unreal.AnimSequenceFactory()
factory.set_editor_property('target_skeleton', mesh.get_editor_property('skeleton'))
attack = asset('Monster_Executioner_Slash', unreal.AnimSequence, factory, ROOT+'/Animations')
controller = attack.controller
controller.open_bracket('Build Monster Executioner slash and recovery', False)
try:
    controller.remove_all_bone_tracks(False)
    controller.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
    controller.set_number_of_frames(unreal.FrameNumber(value=60), False)
    poses = [attack_pose(frame/60) for frame in range(61)]
    for bone in bones:
        keys = [unreal.MathLibrary.t_lerp(bone_at(a, bone), bone_at(b, bone), alpha) for a, b, alpha in poses]
        if str(bone) == 'root':
            keys = [bone_at(idle_pose, bone)]*61
        assert controller.add_bone_curve(bone, False)
        assert controller.set_bone_track_keys(bone, [k.translation for k in keys], [k.rotation for k in keys], [k.scale3d for k in keys], False)
finally:
    controller.close_bracket(False)
attack.set_editor_property('enable_root_motion', False)
attack.set_editor_property('force_root_lock', True)
save(attack)

socket = mesh.find_socket(SOCKET)
assert socket, 'Save SwordSocket on the Monster mesh/skeleton before running setup'
assert str(socket.bone_name) in ['hand_r', 'RightHand'], str(socket.bone_name)
bp = load(BLUEPRINT)
subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
library = unreal.SubobjectDataBlueprintFunctionLibrary
mesh_handle = None
sword_handle = None
for handle in subsystem.k2_gather_subobject_data_for_blueprint(bp):
    obj = library.get_object_for_blueprint(library.get_data(handle), bp)
    if isinstance(obj, unreal.SkeletalMeshComponent) and obj.get_name() == 'CharacterMesh0':
        mesh_handle = handle
    if isinstance(obj, unreal.DevourEnemyWeaponComponent) and obj.get_name().startswith('MonsterSword'):
        sword_handle = handle
assert mesh_handle
component = library.get_object_for_blueprint(library.get_data(mesh_handle), bp)
component.set_skeletal_mesh_asset(mesh)
component.set_editor_property('override_materials', [])
component.set_editor_property('animation_mode', unreal.AnimationMode.ANIMATION_SINGLE_NODE)
component.set_editor_property('anim_class', None)
component.set_editor_property('relative_location', unreal.Vector(x=0., y=0., z=-96.))
component.set_editor_property('relative_rotation', unreal.Rotator(pitch=0., yaw=-90., roll=0.))
if not sword_handle:
    params = unreal.AddNewSubobjectParams(parent_handle=mesh_handle, new_class=unreal.DevourEnemyWeaponComponent, blueprint_context=bp)
    sword_handle, reason = subsystem.add_new_subobject(params)
    assert library.is_handle_valid(sword_handle), str(reason)
    assert subsystem.rename_subobject(sword_handle, 'MonsterSword')
sword = library.get_object_for_blueprint(library.get_data(sword_handle), bp)
sword.set_static_mesh(load(SWORD))
sword.set_editor_property('attachment_bone', SOCKET)
sword.set_editor_property('relative_location', unreal.Vector(x=0., y=0., z=0.))
sword.set_editor_property('relative_rotation', unreal.Rotator(pitch=0., yaw=0., roll=0.))
sword.set_editor_property('relative_scale3d', unreal.Vector(x=1., y=1., z=1.))

cdo = unreal.get_default_object(bp.generated_class())
cdo.set_editor_property('granted_form', unreal.DevourForm.EXECUTIONER)
anim_set = cdo.get_editor_property('anim_set')
anim_set.idle = idle
anim_set.move = move
anim_set.move_reference_speed = 350.
anim_set.attacks = [attack]
cdo.set_editor_property('anim_set', anim_set)
cdo.set_editor_property('hit_react_light', None)
cdo.set_editor_property('hit_react_heavy', None)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)

# Check world-space pose orientation as well as seam compatibility: the mesh
# must stay upright after the component rotation is applied.
rotation = component.get_editor_property('relative_rotation')
assert abs(rotation.pitch) < .01 and abs(rotation.roll) < .01 and abs(rotation.yaw+90.) < .01, rotation
for clip in [idle, move, attack]:
    assert clip.get_editor_property('skeleton') == mesh.get_editor_property('skeleton')
    for t in [0., clip.get_play_length()*.5, clip.get_play_length()]:
        pose = pose_at(clip, t)
        head = unreal.AnimPoseExtensions.get_bone_pose(pose, 'head', unreal.AnimPoseSpaces.WORLD).translation
        root = unreal.AnimPoseExtensions.get_bone_pose(pose, 'root', unreal.AnimPoseSpaces.WORLD).translation
        assert head.z-root.z > 100., (clip.get_name(), t, head, root)
for t in [0., attack.get_play_length()]:
    pose = pose_at(attack, t)
    for bone in bones:
        a, b = bone_at(pose, bone), bone_at(idle_pose, bone)
        assert (a.translation-b.translation).length() < .01, bone
        q, r = a.rotation, b.rotation
        assert abs(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w) > .99999, bone
report = {'blueprint': BLUEPRINT, 'mesh': MESH, 'sword': SWORD, 'socket': SOCKET, 'socket_bone': str(socket.bone_name), 'idle': idle.get_path_name(), 'move': move.get_path_name(), 'attack': attack.get_path_name(), 'source_impact_time': impact_time, 'damage_fraction': contact_fraction, 'rotation': str(rotation)}
Path(unreal.Paths.project_saved_dir(), 'Logs', 'MonsterExecutionerSetup.json').write_text(json.dumps(report, indent=2))
print('MONSTER_EXECUTIONER_SETUP_VERIFIED', report)

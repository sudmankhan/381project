"""Build Rogue-only animation assets and configure BP_Enemy_Beast.

Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>.
Imported source animations are kept separate from generated Rogue clips.
"""
import json
import math
from pathlib import Path
import unreal

ROOT = '/Game/Devour/Enemies/Rogue'
ROGUE = '/Game/Fab/Rogue_Character_Model/rogue_all'
SOURCE = '/Game/Fab/Fight_Animation_Mocap_Pack_10_Animations_/Male_Lowpoly'
MANNEQUIN = '/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple'
ENEMY = '/Game/Devour/Blueprints/Enemies/BP_Enemy_Beast'
KNIFE_FOLDER = '/Game/Fab/Rogue_Character_Model/textures_and_weapons_extracted/Textures_And_Weapons/FBX'
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {}

def load(path):
    asset = unreal.load_asset(path)
    assert asset, path
    return asset

def save(asset):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, False), asset.get_path_name()

def asset(name, cls, factory, folder=ROOT):
    path = folder+'/'+name
    return load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)

def rig(name, mesh):
    result = asset(name, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory(), ROOT+'/Retargeting')
    ctl = unreal.IKRigController.get_controller(result)
    assert ctl.set_skeletal_mesh(mesh)
    assert ctl.apply_auto_generated_retarget_definition(), mesh.get_name()
    ctl.apply_auto_fbik()
    save(result)
    return result

rogue = load(ROGUE)
target_rig = rig('IK_Rogue', rogue)

def import_source_strike():
    path = ROOT+'/SourceAnimations/Fight_RightPunch_02'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return
    source_file = Path(load(SOURCE).get_editor_property('asset_import_data').extract_filenames()[0]).parent/'05_01_003_Hit_punch_R_02.fbx'
    assert source_file.exists(), str(source_file)
    options = unreal.FbxImportUI()
    options.import_mesh = options.import_materials = options.import_textures = False
    options.import_animations = True
    options.skeleton = load(SOURCE).get_editor_property('skeleton')
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    options.anim_sequence_import_data.set_editor_property('animation_length', unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    task = unreal.AssetImportTask()
    task.filename = str(source_file)
    task.destination_path = ROOT+'/SourceAnimations'
    task.destination_name = 'Fight_RightPunch_02'
    task.automated = task.save = True
    task.options = options
    task.factory = unreal.FbxFactory()
    tools.import_asset_tasks([task])
    load(path)

import_source_strike()

def retarget(name, source_mesh, clips):
    source_rig = rig('IK_'+name, source_mesh)
    result = asset('RTG_'+name+'_Rogue', unreal.IKRetargeter, unreal.IKRetargetFactory(), ROOT+'/Retargeting')
    ctl = unreal.IKRetargeterController.get_controller(result)
    ctl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
    ctl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
    ctl.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, source_mesh)
    ctl.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, rogue)
    ctl.add_default_ops()
    ctl.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    ctl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    save(result)
    inputs = unreal.IKRetargetBatchOperationInputs()
    inputs.assets_to_retarget = [unreal.EditorAssetLibrary.find_asset_data(load(p).get_path_name()) for p in clips]
    inputs.source_mesh = source_mesh
    inputs.target_mesh = rogue
    inputs.ik_retarget_asset = result
    inputs.target_path = ROOT+'/Animations'
    inputs.prefix = 'Rogue_'
    inputs.include_referenced_assets = False
    inputs.overwrite_existing_files = True
    outputs = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    assert len(outputs) == len(clips), (name, len(outputs))
    for data in outputs:
        anim = data.get_asset()
        anim.set_editor_property('enable_root_motion', False)
        anim.set_editor_property('force_root_lock', True)
        assert anim.get_editor_property('skeleton') == rogue.get_editor_property('skeleton')
        save(anim)
    report[name] = [str(d.package_name) for d in outputs]

retarget('FightMocap', load(SOURCE), [ROOT+'/SourceAnimations/Fight_RightPunch_02'])
retarget('Mannequin', load(MANNEQUIN), ['/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd'])

opts = unreal.AnimPoseEvaluationOptions()
opts.should_retarget = False
opts.extract_root_motion = False
pose_at = lambda anim, t: unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, t, opts)
bone_at = lambda pose, bone: unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
fight = load(ROOT+'/Animations/Rogue_Fight_RightPunch_02')
report['samples'] = []
for frame in range(17):
    t = fight.get_play_length()*frame/16
    pose = pose_at(fight, t)
    positions = {}
    for name in ['root', 'pelvis', 'head', 'hand_r', 'hand_l', 'foot_r', 'foot_l']:
        p = unreal.AnimPoseExtensions.get_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD).translation
        positions[name] = [p.x, p.y, p.z]
    report['samples'].append({'time': t, 'positions': positions})
report['knife'] = {'bounds': str(load(KNIFE_FOLDER+'/knife1').get_bounds()), 'materials': str(load(KNIFE_FOLDER+'/knife1').static_materials)}
report['docs'] = {}
for cls in [unreal.SubobjectDataSubsystem, unreal.SubobjectDataBlueprintFunctionLibrary, unreal.StaticMesh, unreal.SkeletalMeshComponent, unreal.AnimPoseExtensions]:
    report['docs'][cls.__name__] = {n: getattr(cls, n).__doc__ for n in dir(cls) if not n.startswith('_') and any(s in n for s in ['k2_gather', 'get_object', 'ref_pose', 'get_mesh_description', 'set_position', 'refresh_bone', 'animation_pose', 'get_reference', 'get_socket', 'set_attach'])}
Path(unreal.Paths.project_saved_dir(), 'Logs', 'RogueRetargeting.json').write_text(json.dumps(report, indent=2))
print('ROGUE_RETARGETING_DONE')

# Give the direct clip driver matching start/end poses. The source contains a
# long lead-in; keep its actual hook, with contact at the Beast windup fraction.
guard = pose_at(fight, 0.2)
first_swing = pose_at(fight, 1.25)
finish_swing = pose_at(fight, fight.get_play_length())
bones = [b for b in unreal.AnimPoseExtensions.get_bone_names(guard) if not str(b).startswith('VB ')]
ref_pose = unreal.AnimPoseExtensions.get_reference_pose(rogue.get_editor_property('skeleton'))

def ease(x):
    x = max(0., min(1., x))
    return x*x*x*(x*(x*6.-15.)+10.)

def bake(name, frames, sampler):
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property('target_skeleton', rogue.get_editor_property('skeleton'))
    sequence = asset(name, unreal.AnimSequence, factory, ROOT+'/Animations')
    ctl = sequence.controller
    ctl.open_bracket('Bake Rogue knife combat clip', False)
    try:
        ctl.remove_all_bone_tracks(False)
        ctl.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
        ctl.set_number_of_frames(unreal.FrameNumber(value=frames), False)
        poses = [sampler(i/frames) for i in range(frames+1)]
        for bone in bones:
            transforms = []
            for a, b, alpha in poses:
                value = unreal.MathLibrary.t_lerp(bone_at(a, bone), bone_at(b, bone), alpha)
                if str(bone) == 'root':
                    value = bone_at(ref_pose, bone)
                # Keep the knife gripped while the source locomotion relaxes
                # its hands. Preserve wrist/arm animation for the actual slash.
                if str(bone).endswith('_r') and str(bone).startswith(('thumb_', 'index_', 'middle_', 'ring_', 'pinky_')):
                    value = bone_at(guard, bone)
                transforms.append(value)
            assert ctl.add_bone_curve(bone, False)
            assert ctl.set_bone_track_keys(bone, [t.translation for t in transforms], [t.rotation for t in transforms], [t.scale3d for t in transforms], False)
    finally:
        ctl.close_bracket(False)
    sequence.set_editor_property('enable_root_motion', False)
    sequence.set_editor_property('force_root_lock', True)
    save(sequence)
    return sequence

def idle_sample(t):
    # A slow breathing/sway loop from the source guard, with zero seam velocity.
    p = pose_at(fight, 0.2 + 0.2*(1.-math.cos(t*2*math.pi)))
    return p, p, 0.

idle = bake('Rogue_Knife_Idle', 60, idle_sample)
contact_fraction = (0.7*0.6)/(0.7*0.6 + 0.8*0.7)

def attack_sample(t):
    if t < .12:
        return guard, first_swing, ease(t/.12)
    if t < contact_fraction:
        source_t = 1.25 + (2.03-1.25)*(t-.12)/(contact_fraction-.12)
        p = pose_at(fight, source_t)
        return p, p, 0.
    if t < .83:
        source_t = 2.03 + (fight.get_play_length()-2.03)*(t-contact_fraction)/(.83-contact_fraction)
        p = pose_at(fight, source_t)
        return p, p, 0.
    return finish_swing, guard, ease((t-.83)/.17)

attack = bake('Rogue_Knife_Slash', 30, attack_sample)
jog_source = load(ROOT+'/Animations/Rogue_MF_Unarmed_Jog_Fwd')
def jog_sample(t):
    p = pose_at(jog_source, t*jog_source.get_play_length())
    return p, p, 0.
jog = bake('Rogue_Knife_Jog', round(jog_source.get_play_length()*30), jog_sample)

bp = load(ENEMY)
subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
library = unreal.SubobjectDataBlueprintFunctionLibrary
handles = subsystem.k2_gather_subobject_data_for_blueprint(bp)
mesh_handle = None
knife_handle = None
for handle in handles:
    data = library.get_data(handle)
    obj = library.get_object_for_blueprint(data, bp)
    if isinstance(obj, unreal.SkeletalMeshComponent) and obj.get_name() == 'CharacterMesh0':
        mesh_handle = handle
    if isinstance(obj, unreal.StaticMeshComponent) and obj.get_name().startswith('RogueKnife'):
        knife_handle = handle
assert mesh_handle, 'Inherited character mesh not found'
mesh = library.get_object_for_blueprint(library.get_data(mesh_handle), bp)
mesh.set_skeletal_mesh_asset(rogue)
mesh.set_editor_property('override_materials', [])
mesh.set_editor_property('anim_class', None)
mesh.set_editor_property('animation_mode', unreal.AnimationMode.ANIMATION_SINGLE_NODE)
mesh.set_editor_property('relative_location', unreal.Vector(0, 0, -96))
mesh.set_editor_property('relative_rotation', unreal.Rotator(0, -90, 0))
if not knife_handle:
    params = unreal.AddNewSubobjectParams(parent_handle=mesh_handle, new_class=unreal.DevourEnemyWeaponComponent, blueprint_context=bp)
    knife_handle, reason = subsystem.add_new_subobject(params)
    assert library.is_handle_valid(knife_handle), str(reason)
    assert subsystem.rename_subobject(knife_handle, 'RogueKnife')
knife = library.get_object_for_blueprint(library.get_data(knife_handle), bp)
knife.set_static_mesh(load(KNIFE_FOLDER+'/knife1'))
knife.set_editor_property('attachment_bone', 'hand_r')
knife.set_collision_profile_name('NoCollision')
knife.set_editor_property('can_ever_affect_navigation', False)

# Orient the blade through the fist, along the pinky-to-index direction.
# The imported knife's Z axis is its length, with the handle near Z=0..12cm.
hand = unreal.AnimPoseExtensions.get_bone_pose(guard, 'hand_r', unreal.AnimPoseSpaces.WORLD)
def in_hand(name):
    bone = unreal.AnimPoseExtensions.get_bone_pose(guard, name, unreal.AnimPoseSpaces.WORLD)
    return unreal.MathLibrary.make_relative_transform(bone, hand).translation
index, pinky = in_hand('index_02_r'), in_hand('pinky_02_r')
middle, ring = in_hand('middle_02_r'), in_hand('ring_02_r')
axis = (index-pinky).normal()
width = (in_hand('middle_01_r')-in_hand('middle_03_r')).normal()
rotation = unreal.MathLibrary.make_rot_from_zx(axis, width)
palm = (index+pinky+middle+ring)/4.
knife.set_editor_property('relative_location', palm-axis*6.)
knife.set_editor_property('relative_rotation', rotation)
knife.set_editor_property('relative_scale3d', unreal.Vector(1, 1, 1))

cdo = unreal.get_default_object(bp.generated_class())
cdo.set_editor_property('granted_form', unreal.DevourForm.BEAST)
anim_set = cdo.get_editor_property('anim_set')
anim_set.idle = idle
anim_set.move = jog
anim_set.move_reference_speed = 450.
anim_set.attacks = [attack]
cdo.set_editor_property('anim_set', anim_set)
# These inherited montage defaults target the mannequin, not Rogue's skeleton.
cdo.set_editor_property('hit_react_light', None)
cdo.set_editor_property('hit_react_heavy', None)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)
report['setup'] = {'blueprint': ENEMY, 'mesh': ROGUE, 'knife': knife.get_path_name(), 'grip_location': str(knife.get_editor_property('relative_location')), 'grip_rotation': str(rotation), 'idle': idle.get_path_name(), 'attack': attack.get_path_name(), 'contact_fraction': contact_fraction}
Path(unreal.Paths.project_saved_dir(), 'Logs', 'RogueEnemySetup.json').write_text(json.dumps(report, indent=2))
print('ROGUE_ENEMY_SETUP_DONE')

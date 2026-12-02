"""Retarget HumanM_AttackPolearm01 and replace only Bulwark's enemy attack."""
import json
from pathlib import Path
import unreal

ROOT='/Game/Devour/Enemies/Bulwark'
SOURCE='/Game/Animations/HumanM_AttackPolearm01'
BODY='/Game/Fab/Armored_Guard_Knight_Rig/scene/SkeletalMeshes/BulwarkEnemy'
PREPARE_ONLY='-PolearmPrepareOnly' in unreal.SystemLibrary.get_command_line()
tools=unreal.AssetToolsHelpers.get_asset_tools()
def load(path):
    obj=unreal.load_asset(path)
    assert obj,path
    return obj
def save(obj):
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj,False),obj.get_path_name()
def asset(name,cls,factory,folder):
    path=folder+'/'+name
    return load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name,folder,cls,factory)

source_mesh=load('/Game/Animations/HumanM_Model')
body=load(BODY)
source_rig=asset('IK_HumanM_Polearm',unreal.IKRigDefinition,unreal.IKRigDefinitionFactory(),ROOT+'/Retargeting')
c=unreal.IKRigController.get_controller(source_rig)
assert c.set_skeletal_mesh(source_mesh)
assert c.set_retarget_root('B-hips')
for ch in list(c.get_retarget_chains()):c.remove_retarget_chain(ch.chain_name)
chains=[('Spine','B-spine','B-chest'),('Neck','B-neck','B-head')]
for side,label in [('L','Left'),('R','Right')]:
    chains.extend([(label+'Clavicle',f'B-shoulder_{side}',f'B-shoulder_{side}'),
                   (label+'Arm',f'B-upperArm_{side}',f'B-hand_{side}'),
                   (label+'Leg',f'B-thigh_{side}',f'B-foot_{side}')])
    for name,prefix in [('Thumb','thumb'),('Index','indexFinger'),('Middle','middleFinger'),('Ring','ringFinger'),('Pinky','pinky')]:
        chains.append((label+name,f'B-{prefix}01_{side}',f'B-{prefix}03_{side}'))
for name,start,end in chains:c.add_retarget_chain(name,start,end,'None')
save(source_rig)
target_rig=load(ROOT+'/Retargeting/IK_BulwarkGuard')
retarget=asset('RTG_HumanM_Polearm_Bulwark',unreal.IKRetargeter,unreal.IKRetargetFactory(),ROOT+'/Retargeting')
c=unreal.IKRetargeterController.get_controller(retarget)
c.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE,source_rig)
c.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET,target_rig)
c.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE,source_mesh)
c.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET,body)
c.remove_all_ops()
c.add_default_ops()
c.auto_map_chains(unreal.AutoMapChainType.EXACT,True)
for index in range(c.get_num_retarget_ops()):
    name=str(c.get_op_name(index)).lower()
    if 'run ik rig' in name or 'root motion' in name:c.set_retarget_op_enabled(index,False)
for mode in [unreal.RetargetSourceOrTarget.SOURCE,unreal.RetargetSourceOrTarget.TARGET]:
    c.reset_retarget_pose(c.get_current_retarget_pose_name(mode),[],mode)
save(retarget)
inputs=unreal.IKRetargetBatchOperationInputs()
inputs.assets_to_retarget=[unreal.EditorAssetLibrary.find_asset_data(load(SOURCE).get_path_name())]
inputs.source_mesh=source_mesh
inputs.target_mesh=body
inputs.ik_retarget_asset=retarget
inputs.target_path=ROOT+'/Animations'
inputs.prefix='Bulwark_'
inputs.include_referenced_assets=False
inputs.overwrite_existing_files=True
outputs=unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
assert len(outputs)==1
attack=outputs[0].get_asset()
attack.set_editor_property('enable_root_motion',False)
attack.set_editor_property('force_root_lock',False)
assert attack.get_editor_property('skeleton')==body.get_editor_property('skeleton')
save(attack)

options=unreal.AnimPoseEvaluationOptions()
options.should_retarget=False
samples=[]
for frame in range(61):
    time=attack.get_play_length()*frame/60
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(attack,time,options)
    row={'time':time}
    for bone in ['Pelvis_76','Torso_54','Head_0','Hand_R_47','Foot_R_62','Foot_L_56']:
        p=unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.WORLD).translation
        row[bone]=[p.x*.01,p.y*.01,p.z*.01]
    samples.append(row)
hand=[unreal.Vector(*s['Hand_R_47']) for s in samples]
motion=max((p-hand[0]).length() for p in hand)
assert motion>10.,'Retargeted polearm attack has no hand motion'
assert all(90.<s['Head_0'][2]<240. for s in samples),'Attack has invalid scale or posture height'
peak=max(range(1,60),key=lambda i:(hand[i+1]-hand[i-1]).length())
report={'source':SOURCE,'attack':attack.get_path_name(),'duration':attack.get_play_length(),'hand_travel_cm':motion,'peak_hand_time':samples[peak]['time'],'samples':samples}
Path(unreal.Paths.project_saved_dir(),'Logs','BulwarkHumanMPolearm.json').write_text(json.dumps(report,indent=2))
print('BULWARK_HUMANM_POLEARM_PREPARED',attack.get_path_name(),motion)
if PREPARE_ONLY:raise SystemExit(0)

bp=load('/Game/Devour/Blueprints/Enemies/BP_Enemy_Bulwark')
cdo=unreal.get_default_object(bp.generated_class())
anim_set=cdo.get_editor_property('anim_set')
old_idle=anim_set.idle
old_move=anim_set.move
anim_set.attacks=[attack]
cdo.set_editor_property('anim_set',anim_set)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)
current=unreal.get_default_object(bp.generated_class()).get_editor_property('anim_set')
assert current.idle==old_idle and current.move==old_move
assert list(current.attacks)==[attack]
print('BULWARK_HUMANM_POLEARM_APPLIED')

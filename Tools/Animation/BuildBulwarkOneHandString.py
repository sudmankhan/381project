"""Pose03 spear string for the player: jab, low thrust, sweep, mid thrust.

Preserves the user's already-retargeted low/mid thrusts. Only the two additional
pack animations are adapted to the knight, using the shared guard for alignment.
"""
import json
from pathlib import Path
import unreal

ROOT='/Game/Devour/Animations/BulwarkOneHandString'
PACK='/Game/SpearAnimationsV2/Animations/Character/1Hand/Pose03/'
PREPARE_ONLY='-BulwarkStringPrepareOnly' in unreal.SystemLibrary.get_command_line()
tools=unreal.AssetToolsHelpers.get_asset_tools()
def load(path):
    a=unreal.load_asset(path); assert a,path
    return a
def save(a):assert unreal.EditorAssetLibrary.save_loaded_asset(a,False),a.get_path_name()
def create(name,cls,factory,folder):
    path=folder+'/'+name
    return load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name,folder,cls,factory)
options=unreal.AnimPoseEvaluationOptions(); options.should_retarget=False
options.extract_root_motion=True; options.incorporate_root_motion_into_pose=False
def pose(clip,time):return unreal.AnimPoseExtensions.get_anim_pose_at_time(clip,time,options)
def bone(p,name,space=unreal.AnimPoseSpaces.WORLD):return unreal.AnimPoseExtensions.get_bone_pose(p,name,space)

source_mesh=load('/Game/SpearAnimationsV2/Mannequin/Character/Mesh/SK_Mannequin')
knight=load('/Game/Devour/Characters/MedievalKnight/SK_MedievalKnight')
low=load('/Game/Animations/Bulwark_Thrust_Low')
mid=load('/Game/Animations/Bulwark_Thrust_Mid')
source_rig=create('IK_OneHandSpearSource',unreal.IKRigDefinition,unreal.IKRigDefinitionFactory(),ROOT+'/Retargeting')
c=unreal.IKRigController.get_controller(source_rig)
assert c.set_skeletal_mesh(source_mesh)
for ch in list(c.get_retarget_chains()):c.remove_retarget_chain(ch.chain_name)
assert c.apply_auto_generated_retarget_definition()
save(source_rig)
target_rig=load('/Game/Devour/Characters/MedievalKnight/Retargeting/IK_MedievalKnight')
rtg=create('RTG_OneHandSpear_Knight',unreal.IKRetargeter,unreal.IKRetargetFactory(),ROOT+'/Retargeting')
c=unreal.IKRetargeterController.get_controller(rtg)
for mode,rig,mesh,reference_clip,pelvis in [
    (unreal.RetargetSourceOrTarget.SOURCE,source_rig,source_mesh,load(PACK+'A_1H_03_Thrust_Low'),'pelvis'),
    (unreal.RetargetSourceOrTarget.TARGET,target_rig,knight,low,'Hips')]:
    c.set_ik_rig(mode,rig);c.set_preview_mesh(mode,mesh)
    c.reset_retarget_pose(c.get_current_retarget_pose_name(mode),[],mode)
    ref=unreal.AnimPoseExtensions.get_reference_pose(mesh.get_editor_property('skeleton'))
    guard=pose(reference_clip,0.)
    for name in unreal.AnimPoseExtensions.get_bone_names(ref):
        if str(name).startswith('VB '):continue
        r=bone(ref,name,unreal.AnimPoseSpaces.LOCAL)
        p=bone(guard,name,unreal.AnimPoseSpaces.LOCAL)
        c.set_rotation_offset_for_retarget_pose_bone(name,unreal.MathLibrary.make_relative_transform(p,r).rotation,mode)
    c.set_root_offset_in_retarget_pose(bone(guard,pelvis).translation-bone(ref,pelvis).translation,mode)
c.remove_all_ops();c.add_default_ops();c.auto_map_chains(unreal.AutoMapChainType.EXACT,True)
for i in range(c.get_num_retarget_ops()):
    name=str(c.get_op_name(i)).lower()
    if 'ik chain' in name or 'run ik rig' in name or 'root motion' in name:c.set_retarget_op_enabled(i,False)
save(rtg)
inputs=unreal.IKRetargetBatchOperationInputs()
source_names=['A_1H_03_Jab_Mid','A_1H_03_Swing_Mid']
inputs.assets_to_retarget=[unreal.EditorAssetLibrary.find_asset_data(load(PACK+n).get_path_name()) for n in source_names]
inputs.source_mesh=source_mesh;inputs.target_mesh=knight;inputs.ik_retarget_asset=rtg
inputs.target_path=ROOT;inputs.prefix='Bulwark_';inputs.include_referenced_assets=False;inputs.overwrite_existing_files=True
assert len(unreal.IKRetargetBatchOperation.run_batch_retarget(inputs))==2
jab,sweep=[load(ROOT+'/Bulwark_'+n) for n in source_names]
attacks=[jab,low,sweep,mid]
report={'reviewed_source_folder':'/Game/SpearAnimationsV2/Animations/Character/1Hand','order':[]}
guard=pose(low,0.)
def ease(t):
    t=max(0.,min(1.,t));return t*t*t*(t*(t*6.-15.)+10.)
# Match the short entry/retraction tails to the existing knight guard. The pack's
# jab/sweep left-hand guard is slightly different from its long-thrust guard.
for clip in [jab,sweep]:
    frames=round(clip.get_play_length()*30)
    sampled=[pose(clip,clip.get_play_length()*i/frames) for i in range(frames+1)]
    controller=clip.controller;controller.open_bracket('Match one-hand combo guard seams',False)
    try:
        controller.remove_all_bone_tracks(False)
        controller.set_frame_rate(unreal.FrameRate(numerator=30,denominator=1),False)
        controller.set_number_of_frames(unreal.FrameNumber(value=frames),False)
        for name in unreal.AnimPoseExtensions.get_bone_names(guard):
            if str(name).startswith('VB '):continue
            keys=[];rest=bone(guard,name,unreal.AnimPoseSpaces.LOCAL)
            for i,p in enumerate(sampled):
                t=i/frames;weight=max(1.-ease(t/.08),ease((t-.85)/.15))
                keys.append(unreal.MathLibrary.t_lerp(bone(p,name,unreal.AnimPoseSpaces.LOCAL),rest,weight))
            assert controller.add_bone_curve(name,False)
            assert controller.set_bone_track_keys(name,[k.translation for k in keys],[k.rotation for k in keys],[k.scale3d for k in keys],False)
    finally:controller.close_bracket(False)
    save(clip)
for a in attacks:
    assert a.get_editor_property('skeleton')==knight.get_editor_property('skeleton')
    samples=[pose(a,a.get_play_length()*i/120) for i in range(121)]
    hand=[bone(p,'RightHand').translation for p in samples]
    feet=[bone(p,'RightFoot').translation for p in samples]
    reach=[(bone(p,'RightHand').translation-bone(p,'Hips').translation).y for p in samples]
    # Jab/thrust hit near full extension; sweep hits while crossing forward.
    if a==sweep:
        impact=max(range(12,85),key=lambda i:(hand[i+1]-hand[i-1]).length())/120
    else:
        limit=min(reach)+(max(reach)-min(reach))*.95
        impact=next(i for i,v in enumerate(reach) if v>=limit)/120
    errors=[]
    for name in ['Head','RightHand','LeftHand','LeftFoot','RightFoot']:
        errors.append((bone(samples[0],name).translation-bone(guard,name).translation).length())
    # The user's low/mid clips have a small authored difference in spear-hand
    # position; preserve both files, and use the existing short montage blend.
    assert max(errors)<(.2 if a in [jab,sweep] else 5.),(a.get_name(),'guard mismatch',errors)
    assert max((p-hand[0]).length() for p in hand)>35.,a.get_name()
    assert all(100.<bone(p,'Head').translation.z<400. for p in samples),a.get_name()
    if a in [jab,sweep]:
        a.set_editor_property('enable_root_motion',False)
        a.set_editor_property('force_root_lock',False)
        save(a)
    report['order'].append({'asset':a.get_path_name(),'length':a.get_play_length(),'hit_fraction':impact,
        'guard_position_error_cm':max(errors),'right_foot_travel_cm':max((p-feet[0]).length() for p in feet)})
report.update({'interval':.60,'transition_fraction':.90,'step_scales':[.80,1.05,.95,1.25],
               'reset_seconds':1.,'blend_seconds':.10})
Path(unreal.Paths.project_saved_dir(),'Logs','BulwarkOneHandString.json').write_text(json.dumps(report,indent=2))
unreal.log('BULWARK_ONE_HAND_STRING_PREPARED '+json.dumps(report))
if PREPARE_ONLY:raise SystemExit(0)
bp=load('/Game/Devour/Blueprints/BP_DevourCharacter')
forms=unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.DevourFormComponent)
preserve={p:str(forms.get_editor_property(p)) for p in ['forms','executioner_attack_sequences','beast_attack_sequences','beast_mirrored_attack_sequences','mauler_attack_sequences']}
forms.set_editor_property('bulwark_attack_sequences',attacks)
forms.set_editor_property('bulwark_hit_fractions',[r['hit_fraction'] for r in report['order']])
forms.set_editor_property('bulwark_attack_interval',.60)
forms.set_editor_property('bulwark_blend_time',.10)
timings=forms.get_editor_property('form_timings');timing=timings[unreal.DevourForm.BULWARK]
timing.transition_fraction=.90;timing.step_interval_scales=[.80,1.05,.95,1.25];timing.combo_reset_time=1.
timings[unreal.DevourForm.BULWARK]=timing;forms.set_editor_property('form_timings',timings)
recoveries=forms.get_editor_property('combo_recoveries');recovery=recoveries[unreal.DevourForm.BULWARK]
recovery.sequences=[];recoveries[unreal.DevourForm.BULWARK]=recovery
forms.set_editor_property('combo_recoveries',recoveries)
unreal.BlueprintEditorLibrary.compile_blueprint(bp);save(bp)
current=unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.DevourFormComponent)
assert list(current.get_editor_property('bulwark_attack_sequences'))==attacks
for p,value in preserve.items():assert str(current.get_editor_property(p))==value,p
unreal.log('BULWARK_ONE_HAND_STRING_APPLIED')

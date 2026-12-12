"""Bake simple pack-driven spear jabs directly on the custom enemy arm rig.

The imported rig has extra elbow joints. Solve the native arm geometrically,
using the pack's jab/retraction curves and the authored spear socket grip.
"""
import json, math
from pathlib import Path
import unreal

ROOT='/Game/Devour/Enemies/Bulwark'
PACK='/Game/SpearAnimationsV2/Animations/Character/1Hand/Pose03/'
PREPARE_ONLY='-EnemyJabsPrepareOnly' in unreal.SystemLibrary.get_command_line()
tools=unreal.AssetToolsHelpers.get_asset_tools()
def load(path):
    obj=unreal.load_asset(path);assert obj,path
    return obj
def save(obj):assert unreal.EditorAssetLibrary.save_loaded_asset(obj,False),obj.get_path_name()
def ease(t):
    t=max(0.,min(1.,t));return t*t*t*(t*(t*6.-15.)+10.)
def clone(t):
    out=unreal.Transform();out.translation=t.translation;out.rotation=t.rotation;out.scale3d=t.scale3d
    return out
def axis_x(degrees):
    a=math.radians(degrees)*.5
    return unreal.Quat(x=math.sin(a),y=0.,z=0.,w=math.cos(a))
def inverse(q):
    norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w
    return unreal.Quat(x=-q.x/norm,y=-q.y/norm,z=-q.z/norm,w=q.w/norm)
def unit(v):return v/max(v.length(),.000001)
def between(a,b):
    a,b=unit(a),unit(b);dot=max(-1.,min(1.,a.dot(b)))
    if dot<-.9999:
        p=unit(a.cross(unreal.Vector(1,0,0)))
        if p.length()<.1:p=unit(a.cross(unreal.Vector(0,1,0)))
        return unreal.Quat(x=p.x,y=p.y,z=p.z,w=0.)
    p=a.cross(b);length=math.sqrt(p.x*p.x+p.y*p.y+p.z*p.z+(1.+dot)*(1.+dot))
    return unreal.Quat(x=p.x/length,y=p.y/length,z=p.z/length,w=(1.+dot)/length)
options=unreal.AnimPoseEvaluationOptions();options.should_retarget=False
def pose(a,t):return unreal.AnimPoseExtensions.get_anim_pose_at_time(a,t,options)
def bone(p,n,space=unreal.AnimPoseSpaces.LOCAL):return unreal.AnimPoseExtensions.get_bone_pose(p,n,space)

bp=load('/Game/Devour/Blueprints/Enemies/BP_Enemy_Bulwark')
cdo=unreal.get_default_object(bp.generated_class());anim_set=cdo.get_editor_property('anim_set')
idle,move=anim_set.idle,anim_set.move;guard=pose(idle,0.)
settings=cdo.get_component_by_class(unreal.DevourMeleeComponent).get_editor_property('attack')
windup=max(settings.windup_time,cdo.get_editor_property('min_telegraph_time'))
duration=windup+settings.recovery_time;frames=round(duration*30)
body=load('/Game/Fab/Armored_Guard_Knight_Rig/scene/SkeletalMeshes/BulwarkEnemy')
component=unreal.SkeletalMeshComponent();component.set_skeletal_mesh_asset(body)
names=[str(n) for n in unreal.AnimPoseExtensions.get_bone_names(guard) if not str(n).startswith('VB ')]
parents={n:str(component.get_parent_bone(n)) for n in names}
neutral={n:bone(guard,n) for n in names}
guard_hand=bone(guard,'Hand_R_47',unreal.AnimPoseSpaces.WORLD)
clips=[];report={'windup':windup,'duration':duration,'clips':[]}
for height in ['Mid','Low']:
    source=load(PACK+'A_1H_03_Jab_'+height)
    source_poses=[pose(source,source.get_play_length()*i/120) for i in range(121)]
    reaches=[(bone(p,'hand_r',unreal.AnimPoseSpaces.WORLD).translation-bone(p,'pelvis',unreal.AnimPoseSpaces.WORLD).translation).y for p in source_poses]
    impact_index=max(range(121),key=lambda i:reaches[i]);impact=impact_index*source.get_play_length()/120
    length=source.get_play_length();keys={n:[] for n in names}
    for frame in range(frames+1):
        time=duration*frame/frames
        local={n:clone(v) for n,v in neutral.items()};cache={}
        def world(n):
            if n not in cache:
                parent=parents[n]
                cache[n]=unreal.MathLibrary.compose_transforms(local[n],world(parent)) if parent in local else clone(local[n])
            return cache[n]
        def rotate_world(n,rotation):
            parent=parents[n]
            local[n].rotation=inverse(world(parent).rotation)*rotation if parent in local else rotation
            cache.clear()
        if time<.30:source_time=0.
        elif time<windup-.18:source_time=impact*.45*(time-.30)/(windup-.18-.30)
        elif time<windup:source_time=impact*(.45+.55*(time-(windup-.18))/.18)
        elif time<duration-.30:source_time=impact+(length-impact)*(time-windup)/(duration-.30-windup)
        else:source_time=length
        p=pose(source,source_time)
        reach=(bone(p,'hand_r',unreal.AnimPoseSpaces.WORLD).translation-bone(p,'pelvis',unreal.AnimPoseSpaces.WORLD).translation).y
        stroke=max(-.35,min(1.,(reach-reaches[0])/max(max(reaches)-reaches[0],1.)))
        ready=min(ease(time/.30),1.-ease((time-(duration-.30))/.30))
        if ready<.000001:
            for n in names:keys[n].append(local[n])
            continue
        # Keep the legs/hips in their native planted guard; a small forward chest
        # lean supports the jab without the incompatible imported torso bending.
        rotate_world('Spine_55',axis_x(3.*max(stroke,0.)*ready)*world('Spine_55').rotation)
        shoulder=world('Upperarm_R_50').translation
        elbow=world('Bone_001_49').translation
        hand=world('Hand_R_47').translation
        upper_length=(elbow-shoulder).length();lower_length=(hand-elbow).length();arm=upper_length+lower_length
        side=1. if shoulder.x>world('Pelvis_76').translation.x else -1.
        forward=.15+(.65 if height=='Mid' else .49)*stroke
        down=.40 if height=='Mid' else .62
        # The authored guard faces -Y in this imported mesh's component space.
        target=shoulder+unreal.Vector(side*arm*.18,-arm*forward,-arm*down)
        target=guard_hand.translation+(target-guard_hand.translation)*ready
        direction=unit(target-shoulder);distance=min((target-shoulder).length(),arm*.985)
        target=shoulder+direction*distance
        along=(upper_length*upper_length+distance*distance-lower_length*lower_length)/(2.*distance)
        outward=unreal.Vector(side,0.,-.25)
        resting_pole=unit((elbow-shoulder)-direction*(elbow-shoulder).dot(direction))
        aimed_pole=unit(outward-direction*outward.dot(direction))
        pole=unit(resting_pole*(1.-ready)+aimed_pole*ready)
        solved_elbow=shoulder+direction*along+pole*math.sqrt(max(upper_length*upper_length-along*along,0.))
        rotate_world('Upperarm_R_50',between(elbow-shoulder,solved_elbow-shoulder)*world('Upperarm_R_50').rotation)
        elbow=world('Bone_001_49').translation;hand=world('Hand_R_47').translation
        rotate_world('Bone_001_49',between(hand-elbow,target-elbow)*world('Bone_001_49').rotation)
        angle=(90.+(15.*max(stroke,0.) if height=='Low' else 0.))*ready
        rotate_world('Hand_R_47',axis_x(angle)*guard_hand.rotation)
        for n in names:keys[n].append(local[n])
    factory=unreal.AnimSequenceFactory();factory.set_editor_property('target_skeleton',body.get_editor_property('skeleton'))
    name='Bulwark_Jab_'+height;path=ROOT+'/Animations/'+name
    clip=load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name,ROOT+'/Animations',unreal.AnimSequence,factory)
    controller=clip.controller;controller.open_bracket('Bake native enemy spear jab',False)
    try:
        controller.remove_all_bone_tracks(False)
        controller.set_frame_rate(unreal.FrameRate(numerator=30,denominator=1),False)
        controller.set_number_of_frames(unreal.FrameNumber(value=frames),False)
        for n,values in keys.items():
            assert controller.add_bone_curve(n,False)
            assert controller.set_bone_track_keys(n,[k.translation for k in values],[k.rotation for k in values],[k.scale3d for k in values],False)
    finally:controller.close_bracket(False)
    clip.set_editor_property('enable_root_motion',False);clip.set_editor_property('force_root_lock',False);save(clip)
    contact=pose(clip,windup);contact_hand=bone(contact,'Hand_R_47',unreal.AnimPoseSpaces.WORLD)
    travel=(contact_hand.translation-guard_hand.translation).length()*.01
    # The spear is vertical in the native idle, so the hand's relative rotation
    # must turn its blade toward -Y (the native guard's facing) at impact.
    tip_direction=(contact_hand.rotation*inverse(guard_hand.rotation)).rotate_vector(unreal.Vector(0,0,1))
    assert travel>25. and tip_direction.y<-.85,(height,travel,tip_direction)
    for t in [0.,duration]:
        endpoint=pose(clip,t)
        for n in names:
            a,b=bone(endpoint,n),neutral[n];q,r=a.rotation,b.rotation
            assert (a.translation-b.translation).length()<.01
            assert abs(q.x*r.x+q.y*r.y+q.z*r.z+q.w*r.w)>.9999
    clips.append(clip)
    report['clips'].append({'asset':clip.get_path_name(),'source':source.get_path_name(),'impact_seconds':windup,'hand_travel_cm':travel,'spear_forward_dot':-tip_direction.y})
Path(unreal.Paths.project_saved_dir(),'Logs','BulwarkEnemyJabs.json').write_text(json.dumps(report,indent=2))
unreal.log('BULWARK_ENEMY_JABS_PREPARED '+json.dumps(report))
if PREPARE_ONLY:raise SystemExit(0)
anim_set.attacks=clips;cdo.set_editor_property('anim_set',anim_set)
unreal.BlueprintEditorLibrary.compile_blueprint(bp);save(bp)
current=unreal.get_default_object(bp.generated_class()).get_editor_property('anim_set')
assert current.idle==idle and current.move==move and list(current.attacks)==clips
unreal.log('BULWARK_ENEMY_JABS_APPLIED')

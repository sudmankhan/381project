"""Put the Infernal Dragon Demon on BP_DevourBoss.

Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>.
The pack ships one idle clip and untextured materials, so this builds textured
material instances and bakes walk, attack and death clips from the mannequin's.
The IK rig auto setup doesn't recognise this 3ds Max biped, so the bake copies
each mapped bone's world rotation change instead. Imported assets stay read-only.
"""
import math
import unreal

OUT = '/Game/Devour/Enemies/Boss'
BLUEPRINT = '/Game/Devour/Blueprints/BP_DevourBoss'
MANNEQUIN = '/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple'
# the boss was first fitted at 2.5 mesh scale with the c++ reach numbers, SIZE grows both from there
SIZE = 1.375
MESH_SCALE = 2.5 * SIZE
# before the boss scale, the c++ 42 grown by SIZE
CAPSULE_RADIUS = 42.0 * SIZE
# bigger areas take longer to walk out of at the player's 450 cm/s, so these tells are longer
SWING_WINDUP = 0.8
COMBO_WINDUP = 0.7
SPIN_WINDUP = 1.2
LEAP_WINDUP = 1.1
# legs this long take slower strides
WALK_STRETCH = 1.5
# share of an attack clip where the blow lands, the boss swings have equal windup and recovery
CONTACT = 0.5
tools = unreal.AssetToolsHelpers.get_asset_tools()
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous(['/Game/Fab', '/Game/Devour', '/Game/Characters'], True)
# the pack folder has a long dash in its name, so look it up instead of spelling it
PACK = [str(p) for p in registry.get_sub_paths('/Game/Fab', False) if 'Dragon_Demon' in str(p)][0]


def load(path):
    result = unreal.load_asset(path)
    assert result, path
    return result


def save(obj):
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, False), obj.get_path_name()


def asset(name, cls, factory, folder):
    path = folder + '/' + name
    return load(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)


# --- materials ---------------------------------------------------------------

def material(slot_source, texture_prefix, base_name):
    result = asset('MI_DragonDemon_' + texture_prefix, unreal.MaterialInstanceConstant,
                   unreal.MaterialInstanceConstantFactoryNew(), OUT + '/Materials')
    lib = unreal.MaterialEditingLibrary
    lib.set_material_instance_parent(result, slot_source.get_editor_property('parent'))
    lib.set_material_instance_texture_parameter_value(result, 'DiffuseColorMap', load(PACK + '/' + base_name))
    lib.set_material_instance_scalar_parameter_value(result, 'DiffuseColorMapWeight', 1.0)
    lib.set_material_instance_texture_parameter_value(result, 'NormalMap', load(PACK + '/' + texture_prefix + 'Normal'))
    lib.set_material_instance_scalar_parameter_value(result, 'NormalMapWeight', 1.0)
    lib.set_material_instance_vector_parameter_value(result, 'SpecularColor', unreal.LinearColor(0.1, 0.1, 0.1, 1.0))
    lib.update_material_instance(result)
    save(result)
    return result


def feather_material():
    """the wings are flat feather cards, cut out by the texture's alpha"""
    path = OUT + '/Materials/M_DragonDemon_Wing'
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return load(path)
    result = asset('M_DragonDemon_Wing', unreal.Material, unreal.MaterialFactoryNew(), OUT + '/Materials')
    lib = unreal.MaterialEditingLibrary
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    result.set_editor_property('two_sided', True)
    # high enough to trim the white fringe off the feather edges
    result.set_editor_property('opacity_mask_clip_value', 0.6)
    color = lib.create_material_expression(result, unreal.MaterialExpressionTextureSample, -400, 0)
    color.set_editor_property('texture', load(PACK + '/WingBaseColor'))
    normal = lib.create_material_expression(result, unreal.MaterialExpressionTextureSample, -400, 300)
    normal.set_editor_property('texture', load(PACK + '/WingNormal'))
    normal.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    rough = lib.create_material_expression(result, unreal.MaterialExpressionConstant, -400, 550)
    rough.set_editor_property('r', 0.8)
    assert lib.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(color, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
    assert lib.connect_material_property(normal, 'RGB', unreal.MaterialProperty.MP_NORMAL)
    assert lib.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    lib.set_material_usage(result, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    lib.recompile_material(result)
    save(result)
    return result


mesh = load(PACK + '/Idle')
slots = [m.material_interface for m in mesh.materials]
# slot order on the mesh: 01 body, 02 swords and wing bones, 03 feathers
materials = [material(slots[0], 'Body', 'BodyBaseColor'), material(slots[1], 'Wep', 'WepBasecolor'), feather_material()]

# --- quaternion helpers, (x, y, z, w) -----------------------------------------

def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw*bx + ax*bw + ay*bz - az*by,
            aw*by - ax*bz + ay*bw + az*bx,
            aw*bz + ax*by - ay*bx + az*bw,
            aw*bw - ax*bx - ay*by - az*bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qnorm(q):
    length = math.sqrt(sum(c*c for c in q))
    return tuple(c/length for c in q)


def qrot(q, v):
    return qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))[:3]


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def mul(a, b):
    return tuple(x * y for x, y in zip(a, b))


def unit(v):
    length = math.sqrt(sum(c*c for c in v))
    return tuple(c/length for c in v)


def swing(a, b):
    """shortest rotation taking direction a onto direction b"""
    a, b = unit(a), unit(b)
    cross = (a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0])
    return qnorm((cross[0], cross[1], cross[2], 1.0 + sum(x*y for x, y in zip(a, b))))


def unpack(t):
    q, p, s = t.rotation, t.translation, t.scale3d
    return ((q.x, q.y, q.z, q.w), (p.x, p.y, p.z), (s.x, s.y, s.z))


options = unreal.AnimPoseEvaluationOptions()
options.should_retarget = False
options.extract_root_motion = False
poses = unreal.AnimPoseExtensions


def pose_at(clip, t):
    return poses.get_anim_pose_at_time(clip, t, options)


def world(pose, bone):
    return unpack(poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD))


def local(pose, bone):
    return unpack(poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL))


# --- skeletons ----------------------------------------------------------------

idle = load(PACK + '/Idle_Anim')
source_mesh = load(MANNEQUIN)
source_ref = poses.get_reference_pose(source_mesh.skeleton)
target_ref = poses.get_reference_pose(mesh.skeleton)
modifier = unreal.SkeletonModifier()
assert modifier.set_skeletal_mesh(mesh)
bones = [str(b) for b in poses.get_bone_names(target_ref)]
parents = {b: str(modifier.get_parent_name(b)) for b in bones}


def depth(bone):
    return 0 if parents[bone] not in parents else 1 + depth(parents[bone])


# target bone -> source bone
MAP = {'Bip01-Pelvis': 'pelvis', 'Bip01-Spine': 'spine_01', 'Bip01-Spine1': 'spine_02',
       'Bip01-Spine2': 'spine_03', 'Bip01-Spine3': 'spine_04', 'Bip01-Neck': 'neck_01', 'Bip01-Head': 'head'}
# limbs also get their rest direction lined up with the mannequin's: bone -> (target child, source child)
ALIGN = {}
for side, s in (('L', 'l'), ('R', 'r')):
    chains = [(('Clavicle', 'clavicle'), ('UpperArm', 'upperarm'), ('Forearm', 'lowerarm'), ('Hand', 'hand')),
              (('Thigh', 'thigh'), ('Calf', 'calf'), ('Foot', 'foot'))]
    for chain in chains:
        for i, (target, source) in enumerate(chain):
            name = 'Bip01-%s-%s' % (side, target)
            MAP[name] = source + '_' + s
            if i + 1 < len(chain) and target != 'Clavicle':
                ALIGN[name] = ('Bip01-%s-%s' % (side, chain[i+1][0]), chain[i+1][1] + '_' + s)
    # the hand follows its forearm's correction, the foot stays flat
    ALIGN['Bip01-%s-Hand' % side] = ALIGN['Bip01-%s-Forearm' % side]
# the swords hang off the root, not the hands, so they have to be carried along
SWORDS = {'L_Sward_Dummy': 'Bip01-L-Hand', 'R_Sward_Dummy': 'Bip01-R-Hand'}


def under_sword(bone):
    return bone in SWORDS or (bone in parents and under_sword(parents[bone]))


# parents before children, and the swords last so the hands are already solved
bones.sort(key=lambda b: (under_sword(b), depth(b)))

# mannequin faces +Y, the demon faces +X
YAW = (0.0, 0.0, -math.sin(math.pi/4), math.cos(math.pi/4))

target_rest = {}
for bone, source in MAP.items():
    rotation = world(target_ref, bone)[0]
    if bone in ALIGN:
        key = ALIGN[bone]
        owner = bone if not bone.endswith('Hand') else bone.replace('Hand', 'Forearm')
        target_dir = sub(world(target_ref, key[0])[1], world(target_ref, owner)[1])
        source_dir = qrot(YAW, sub(world(source_ref, key[1])[1], world(source_ref, MAP[owner])[1]))
        rotation = qmul(swing(target_dir, source_dir), rotation)
    target_rest[bone] = rotation

leg_ratio = world(target_ref, 'Bip01-Pelvis')[1][2] / world(source_ref, 'pelvis')[1][2]
idle_start = pose_at(idle, 0.0)
sword_offsets = {}
for sword, hand in SWORDS.items():
    hq, hp, _ = world(idle_start, hand)
    sq, sp, _ = world(idle_start, sword)
    sword_offsets[sword] = (qmul(qinv(hq), sq), qrot(qinv(hq), sub(sp, hp)))


def retarget_frame(source_pose, idle_pose, drift):
    """local transforms for every demon bone. drift is horizontal root travel to take back out"""
    result, solved = {}, {}
    for bone in bones:
        parent = parents[bone]
        pq, pp, ps = solved.get(parent, ((0.0, 0.0, 0.0, 1.0), (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)))
        # wings, cape, fingers and face keep doing what they do in the idle
        q, t, s = local(idle_pose, bone)
        wq = qmul(pq, q)
        wp = add(pp, qrot(pq, mul(ps, t)))
        if bone in MAP:
            source = MAP[bone]
            delta = qmul(world(source_pose, source)[0], qinv(world(source_ref, source)[0]))
            delta = qmul(qmul(YAW, delta), qinv(YAW))
            wq = qnorm(qmul(delta, target_rest[bone]))
        if bone == 'Bip01-Pelvis':
            moved = sub(sub(world(source_pose, 'pelvis')[1], world(source_ref, 'pelvis')[1]), drift)
            wp = add(world(target_ref, bone)[1], tuple(c * leg_ratio for c in qrot(YAW, moved)))
        if bone in SWORDS:
            hq, hp, _ = solved[SWORDS[bone]]
            oq, op = sword_offsets[bone]
            wq = qmul(hq, oq)
            wp = add(hp, qrot(hq, op))
        ws = mul(ps, s)
        solved[bone] = (wq, wp, ws)
        local_t = tuple(c / k for c, k in zip(qrot(qinv(pq), sub(wp, pp)), ps))
        result[bone] = (qnorm(qmul(qinv(pq), wq)), local_t, s)
    return result, solved


def bake(name, source, seconds, source_time, loop_drift):
    """source_time maps 0..1 of the new clip to a time in the source clip"""
    frames = max(2, int(round(seconds * 30)))
    start = world(pose_at(source, 0.0), 'pelvis')[1]
    end = world(pose_at(source, source.get_play_length()), 'pelvis')[1]
    keys = []
    for frame in range(frames + 1):
        alpha = frame / frames
        t = source_time(alpha)
        share = t / source.get_play_length()
        drift = ((end[0]-start[0])*share, (end[1]-start[1])*share, 0.0) if loop_drift else (0.0, 0.0, 0.0)
        # whole idle cycles, so the wings don't pop when the walk loops
        cycles = max(1, round(seconds / idle.get_play_length()))
        idle_time = (alpha * cycles % 1.0) * idle.get_play_length()
        keys.append(retarget_frame(pose_at(source, t), pose_at(idle, idle_time), drift)[0])
    return write_clip(name, keys)


def write_clip(name, keys):
    frames = len(keys) - 1
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property('target_skeleton', mesh.skeleton)
    sequence = asset(name, unreal.AnimSequence, factory, OUT + '/Animations')
    controller = sequence.controller
    controller.open_bracket('Bake dragon demon clip', False)
    try:
        controller.remove_all_bone_tracks(False)
        controller.set_frame_rate(unreal.FrameRate(numerator=30, denominator=1), False)
        controller.set_number_of_frames(unreal.FrameNumber(value=frames), False)
        for bone in bones:
            track = [k[bone] for k in keys]
            assert controller.add_bone_curve(bone, False), bone
            assert controller.set_bone_track_keys(
                bone, [unreal.Vector(*k[1]) for k in track], [unreal.Quat(*k[0]) for k in track],
                [unreal.Vector(*k[2]) for k in track], False), bone
    finally:
        controller.close_bracket(False)
    sequence.set_editor_property('enable_root_motion', False)
    sequence.set_editor_property('force_root_lock', True)
    save(sequence)
    return sequence


def plain(name, path, stretch):
    source = load(path)
    length = source.get_play_length()
    return bake(name, source, length * stretch, lambda a: a * length, True)


def attack(name, path):
    """warps the clip so the fastest hand movement lands on the hit"""
    source = load(path)
    length = source.get_play_length()
    times = [length * i / 60 for i in range(61)]
    hands = [[world(pose_at(source, t), h)[1] for h in ('hand_r', 'hand_l')] for t in times]
    speed = lambda i: max(math.dist(hands[i+1][k], hands[i-1][k]) for k in (0, 1))
    impact = times[max(range(6, 55), key=speed)]
    warp = lambda a: impact * a / CONTACT if a < CONTACT else impact + (length - impact) * (a - CONTACT) / (1 - CONTACT)
    return bake(name, source, 1.6, warp, True)


walk_source = '/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd'
walk = plain('Demon_Walk', walk_source, WALK_STRETCH)
attacks = [attack('Demon_Attack_A', '/Game/Devour/Animations/Attack_A_Med'),
           attack('Demon_Attack_C', '/Game/Devour/Animations/Attack_C_Med')]
death_source = load('/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01')
death = bake('Demon_Death', death_source, death_source.get_play_length(),
             lambda a: a * death_source.get_play_length(), False)

# --- slam and leap, posed by hand ---------------------------------------------
# no source clip does a two sword smash or fits this body in the air, so these are keyed as
# hand, blade, spine, hip, foot and wing targets (demon space: +X forward, -Y left, floor at 0)

def scaled(v, k):
    return tuple(c * k for c in v)


def length_of(v):
    return math.sqrt(sum(c*c for c in v))


def cross(a, b):
    return (a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0])


def axis_angle(axis, degrees):
    half = math.radians(degrees) / 2
    a = unit(axis)
    return (a[0]*math.sin(half), a[1]*math.sin(half), a[2]*math.sin(half), math.cos(half))


def nlerp(a, b, t):
    if sum(x*y for x, y in zip(a, b)) < 0:
        b = tuple(-c for c in b)
    return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))


def lerp(a, b, t):
    if isinstance(a, tuple):
        return tuple(x + (y - x) * t for x, y in zip(a, b))
    return a + (b - a) * t


# where each sword's tip is in the idle pose, measured off the mesh (the weapon bones don't point along the blade)
BLADE_TIPS = {'L': (63., -18., 52.), 'R': (39., 45., 49.)}
blade_local, tip_local = {}, {}
for side, tip in BLADE_TIPS.items():
    hq, hp, _ = world(idle_start, 'Bip01-%s-Hand' % side)
    tip_local[side] = qrot(qinv(hq), sub(tip, hp))
    blade_local[side] = unit(tip_local[side])

foot_home = {s: world(idle_start, 'Bip01-%s-Foot' % s)[1] for s in 'LR'}
foot_turn = {s: world(idle_start, 'Bip01-%s-Foot' % s)[0] for s in 'LR'}


def posed_frame(key, idle_time):
    """local transforms for one frame of a keyed pose"""
    idle_pose = pose_at(idle, idle_time)
    solved, result = {}, {}

    def forward_kinematics(bone, override=None):
        parent = parents[bone]
        pq, pp, ps = solved.get(parent, ((0., 0., 0., 1.), (0., 0., 0.), (1., 1., 1.)))
        q, t, s = local(idle_pose, bone)
        wq = qmul(pq, q) if override is None else override
        wp = add(pp, qrot(pq, mul(ps, t)))
        if bone == 'Bip01-Pelvis':
            wp = add(wp, key['hips'])
        solved[bone] = (wq, wp, mul(ps, s))
        return wq, wp

    def child_position(bone, wq, wp, child):
        return add(wp, qrot(wq, mul(solved[bone][2], local(idle_pose, child)[1])))

    def reach(upper, lower, end, goal, pole, end_turn):
        """two bone ik: aims upper and lower so end lands on goal, elbow or knee toward pole"""
        wq, wp = forward_kinematics(upper)
        mid = child_position(upper, wq, wp, lower)
        a = length_of(sub(mid, wp))
        b = length_of(mul(solved[upper][2], local(idle_pose, end)[1]))
        line = sub(goal, wp)
        d = max(abs(a - b) + 0.01, min(length_of(line), a + b - 0.01))
        line = unit(line)
        side = sub(pole, scaled(line, sum(x*y for x, y in zip(pole, line))))
        side = unit(side)
        along = (a*a - b*b + d*d) / (2*d)
        elbow = add(wp, add(scaled(line, along), scaled(side, math.sqrt(max(a*a - along*along, 0.)))))
        forward_kinematics(upper, qnorm(qmul(swing(sub(mid, wp), sub(elbow, wp)), wq)))
        lq, lp = forward_kinematics(lower)
        tip = child_position(lower, lq, lp, end)
        wrist = add(wp, scaled(line, d))
        forward_kinematics(lower, qnorm(qmul(swing(sub(tip, lp), sub(wrist, lp)), lq)))
        eq, _ = forward_kinematics(end)
        forward_kinematics(end, end_turn(eq))

    done = set()
    for bone in bones:
        if bone in done or under_sword(bone):
            continue
        arm = next((s for s in 'LR' if bone == 'Bip01-%s-UpperArm' % s), None)
        leg = next((s for s in 'LR' if bone == 'Bip01-%s-Thigh' % s), None)
        if arm:
            mirror = -1. if arm == 'L' else 1.
            goal = mul(key['hand'], (1., mirror, 1.))
            blade = unit(mul(key['blade'], (1., mirror, 1.)))
            names = ['Bip01-%s-%s' % (arm, n) for n in ('UpperArm', 'Forearm', 'Hand')]
            reach(names[0], names[1], names[2], goal, (-0.4, mirror, -0.3),
                  lambda q, arm=arm, blade=blade: qnorm(qmul(swing(qrot(q, blade_local[arm]), blade), q)))
            done.update(names)
            continue
        if leg:
            mirror = -1. if leg == 'L' else 1.
            names = ['Bip01-%s-%s' % (leg, n) for n in ('Thigh', 'Calf', 'Foot')]
            goal = add(foot_home[leg], key['foot'])
            reach(names[0], names[1], names[2], goal, (1., 0.35 * mirror, 0.),
                  lambda q, leg=leg: qnorm(qmul(axis_angle((0., 1., 0.), key['toe']), foot_turn[leg])))
            done.update(names)
            continue
        wq, _ = forward_kinematics(bone)
        # positive pitch leans the body forward, split over the spine
        if bone in ('Bip01-Spine', 'Bip01-Spine1', 'Bip01-Spine2', 'Bip01-Spine3'):
            forward_kinematics(bone, qnorm(qmul(axis_angle((0., 1., 0.), key['lean'] / 4), wq)))
        elif bone == 'Bip01-Head':
            forward_kinematics(bone, qnorm(qmul(axis_angle((0., 1., 0.), key['head']), wq)))
        elif bone in ('L_Wing01', 'R_Wing01'):
            mirror = -1. if bone[0] == 'L' else 1.
            turn = qmul(axis_angle((0., 0., 1.), mirror * key['sweep']), axis_angle((1., 0., 0.), mirror * key['wing']))
            forward_kinematics(bone, qnorm(qmul(turn, wq)))

    # blend toward the untouched idle by the key's weight, then hang the swords off the final hands
    weight = key['weight']
    final = {}
    for bone in bones:
        if under_sword(bone):
            continue
        parent = parents[bone]
        pq, pp, ps = solved.get(parent, ((0., 0., 0., 1.), (0., 0., 0.), (1., 1., 1.)))
        wq, wp, ws = solved[bone]
        posed_q = qnorm(qmul(qinv(pq), wq))
        posed_t = tuple(c / k for c, k in zip(qrot(qinv(pq), sub(wp, pp)), ps))
        iq, it, s = local(idle_pose, bone)
        final[bone] = (nlerp(iq, posed_q, weight), lerp(it, posed_t, weight), s)
    placed = {}
    for bone in bones:
        parent = parents[bone]
        pq, pp, ps = placed.get(parent, ((0., 0., 0., 1.), (0., 0., 0.), (1., 1., 1.)))
        if bone in SWORDS:
            hq, hp, _ = placed[SWORDS[bone]]
            oq, op = sword_offsets[bone]
            wq, wp = qmul(hq, oq), add(hp, qrot(hq, op))
            _, _, s = local(idle_pose, bone)
            final[bone] = (qnorm(qmul(qinv(pq), wq)), tuple(c / k for c, k in zip(qrot(qinv(pq), sub(wp, pp)), ps)), s)
        elif under_sword(bone):
            final[bone] = local(idle_pose, bone)
        q, t, s = final[bone]
        placed[bone] = (qmul(pq, q), add(pp, qrot(pq, mul(ps, t))), mul(ps, s))
    return final, placed


def key(**values):
    base = dict(weight=1., hips=(0., 0., 0.), lean=0., head=0., hand=(6., 22., 36.), blade=(0.3, 0.3, 1.),
                foot=(0., 0., 0.), toe=0., wing=0., sweep=0.)
    base.update(values)
    return base


def keyed(name, seconds, keys):
    """keys is a list of (share of the clip, pose, ease), eased from the key before"""
    frames = max(2, int(round(seconds * 30)))
    baked = []
    for frame in range(frames + 1):
        alpha = frame / frames
        after = next(i for i, k in enumerate(keys) if k[0] >= alpha - 1e-6)
        if after == 0:
            pose = keys[0][1]
        else:
            (t0, a, _), (t1, b, ease) = keys[after - 1], keys[after]
            x = min(max((alpha - t0) / (t1 - t0), 0.), 1.)
            x = {'smooth': x*x*(3 - 2*x), 'in': x*x*x, 'out': 1 - (1 - x)**3}[ease]
            pose = {n: lerp(a[n], b[n], x) for n in a}
        baked.append(posed_frame(pose, (alpha * seconds) % idle.get_play_length())[0])
    return write_clip(name, baked)


# hands are given for the right side, the left mirrors them
ready = key(weight=0.)
lift = key(lean=-10., head=5., hips=(-2., 0., 1.), hand=(6., 15., 66.), blade=(0.1, 0.25, 1.), wing=20.)
overhead = key(lean=-22., head=12., hips=(-3., 0., 1.), hand=(-4., 9., 73.), blade=(-0.55, 0.12, 1.), wing=38.)
arc = key(lean=8., hips=(1., 0., -2.), hand=(20., 10., 62.), blade=(0.8, 0.12, 0.65), wing=15.)
smash = key(lean=52., head=-28., hips=(3., 0., -10.), hand=(27., 10., 18.), blade=(1., 0.1, -0.27), wing=-22., sweep=15.)
buried = key(lean=56., head=-24., hips=(3., 0., -11.), hand=(26., 10., 16.), blade=(1., 0.1, -0.26), wing=-16., sweep=10.)

crouch = key(lean=34., head=-20., hips=(-3., 0., -11.), hand=(-12., 24., 28.), blade=(-1., 0.35, 0.15), wing=36.)
takeoff = key(lean=14., head=-6., hips=(1., 0., 1.), hand=(-10., 24., 40.), blade=(-0.8, 0.4, 0.5), wing=-30., foot=(-6., 0., 2.), toe=35.)
apex = key(lean=-16., head=10., hips=(0., 0., 2.), hand=(-3., 10., 72.), blade=(-0.6, 0.15, 1.), wing=40., foot=(-2., 0., 17.), toe=20.)
falling = key(lean=12., head=-10., hand=(15., 11., 66.), blade=(0.55, 0.15, 0.85), wing=30., foot=(6., 0., 4.), toe=-10.)
landed = key(lean=50., head=-26., hips=(2., 0., -12.), hand=(25., 17., 17.), blade=(1., 0.3, -0.28), wing=-28., sweep=18.)

# each pair lasts as long as the c++ timer it plays over, so the blow lands on the damage
slam_raise = keyed('Demon_Slam_Raise', 1.4, [(0., ready, 'smooth'), (0.34, lift, 'smooth'), (0.6, overhead, 'out'),
                                            (0.84, overhead, 'smooth'), (0.91, arc, 'in'), (1., smash, 'out')])
slam_recover = keyed('Demon_Slam_Recover', 1.2, [(0., smash, 'smooth'), (0.1, buried, 'out'), (0.45, buried, 'smooth'),
                                                (1., ready, 'smooth')])
leap_windup = keyed('Demon_Leap_Windup', LEAP_WINDUP, [(0., ready, 'smooth'), (0.55, crouch, 'out'), (1., crouch, 'smooth')])
leap_air = keyed('Demon_Leap_Air', 0.75, [(0., crouch, 'smooth'), (0.18, takeoff, 'out'), (0.52, apex, 'smooth'),
                                          (0.78, falling, 'smooth'), (1., landed, 'in')])
leap_land = keyed('Demon_Leap_Land', 1.2, [(0., landed, 'smooth'), (0.4, landed, 'smooth'), (1., ready, 'smooth')])

# the two smashes have to finish with both blades low and out in front
for clip in (slam_raise, leap_air):
    last = pose_at(clip, clip.get_play_length())
    for side in 'LR':
        hq, hp, _ = world(last, 'Bip01-%s-Hand' % side)
        tip = add(hp, qrot(hq, tip_local[side]))
        unreal.log('DRAGONBOSS %s %s tip %.0f %.0f %.0f' % ((clip.get_name(), side) + tip))
        assert tip[0] > 60. and -6. < tip[2] < 10., (clip.get_name(), side, tip)

# --- blueprint ----------------------------------------------------------------

bp = load(BLUEPRINT)
subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
library = unreal.SubobjectDataBlueprintFunctionLibrary
component = None
for handle in subsystem.k2_gather_subobject_data_for_blueprint(bp):
    obj = library.get_object_for_blueprint(library.get_data(handle), bp)
    if isinstance(obj, unreal.SkeletalMeshComponent) and obj.get_name() == 'CharacterMesh0':
        component = obj
assert component
component.set_skeletal_mesh_asset(mesh)
component.set_editor_property('override_materials', materials)
component.set_editor_property('animation_mode', unreal.AnimationMode.ANIMATION_SINGLE_NODE)
component.set_editor_property('anim_class', None)
component.set_editor_property('relative_location', unreal.Vector(x=0., y=0., z=-96.))
component.set_editor_property('relative_rotation', unreal.Rotator(pitch=0., yaw=0., roll=0.))
component.set_editor_property('relative_scale3d', unreal.Vector(x=MESH_SCALE, y=MESH_SCALE, z=MESH_SCALE))

cdo = unreal.get_default_object(bp.generated_class())
cdo.get_editor_property('capsule_component').set_editor_property('capsule_radius', CAPSULE_RADIUS)
# how fast the planted foot travels under the body, in game units, so the walk doesn't skate
samples = []
for i in range(31):
    frame_pose = pose_at(walk, walk.get_play_length() * i / 30)
    samples.append([world(frame_pose, 'Bip01-%s-Foot' % s)[1] for s in 'LR'])
travel = []
for a, b in zip(samples, samples[1:]):
    planted = 0 if a[0][2] < a[1][2] else 1
    travel.append(abs(b[planted][0] - a[planted][0]))
reference_speed = sum(travel) / walk.get_play_length() * MESH_SCALE * cdo.get_editor_property('boss_scale')

anim_set = cdo.get_editor_property('anim_set')
anim_set.set_editor_property('idle', idle)
anim_set.set_editor_property('move', walk)
anim_set.set_editor_property('move_reference_speed', max(reference_speed, 1.0))
anim_set.set_editor_property('attacks', attacks)
anim_set.set_editor_property('death', death)
cdo.set_editor_property('anim_set', anim_set)
cdo.set_editor_property('hit_react_light', None)
cdo.set_editor_property('hit_react_heavy', None)
for name, clip in (('slam_raise_clip', slam_raise), ('slam_recover_clip', slam_recover),
                   ('leap_windup_clip', leap_windup), ('leap_air_clip', leap_air), ('leap_land_clip', leap_land)):
    cdo.set_editor_property(name, clip)

# reach and walls, always worked out from the c++ numbers so running this twice doesn't compound.
# leap height stays, a taller jump would only bury the boss in the ceiling
native = unreal.get_default_object(unreal.DevourBoss)
for name in ('slam_length', 'slam_width', 'spin_radius', 'leap_radius', 'summon_radius',
             'wall_length', 'wall_thickness', 'wall_height', 'laser_length', 'laser_width'):
    cdo.set_editor_property(name, native.get_editor_property(name) * SIZE)
distance = native.get_editor_property('wall_distance')
cdo.set_editor_property('wall_distance', unreal.Vector2D(distance.x * SIZE, distance.y * SIZE))

patterns = []
for source in native.get_editor_property('patterns'):
    pattern = source.copy()
    value = pattern.get_editor_property('max_range')
    # 6000 already means anywhere in the room
    if value < 6000.0:
        pattern.set_editor_property('max_range', value * SIZE)
    patterns.append(pattern)
cdo.set_editor_property('patterns', patterns)

swing_data = native.get_editor_property('melee').get_editor_property('attack').copy()
for name in ('range', 'radius'):
    swing_data.set_editor_property(name, swing_data.get_editor_property(name) * SIZE)
# equal halves keep the blow in the attack clips on the hit
swing_data.set_editor_property('windup_time', SWING_WINDUP)
swing_data.set_editor_property('recovery_time', SWING_WINDUP)
cdo.get_editor_property('melee').set_editor_property('attack', swing_data)
cdo.set_editor_property('combo_windup', COMBO_WINDUP)
cdo.set_editor_property('spin_windup', SPIN_WINDUP)
cdo.set_editor_property('leap_windup', LEAP_WINDUP)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)

# the bake has to leave the demon upright, with the swords still in its hands
for clip in [walk] + attacks:
    for i in range(5):
        frame_pose = pose_at(clip, clip.get_play_length() * i / 4)
        head = world(frame_pose, 'Bip01-Head')[1]
        assert head[2] > 30.0, (clip.get_name(), i, head)
        for sword, hand in SWORDS.items():
            gap = math.dist(world(frame_pose, sword)[1], world(frame_pose, hand)[1])
            rest = math.dist(world(idle_start, sword)[1], world(idle_start, hand)[1])
            assert abs(gap - rest) < 0.5, (clip.get_name(), sword, gap, rest)
unreal.log('DRAGONBOSS done, walk reference speed %.0f' % reference_speed)

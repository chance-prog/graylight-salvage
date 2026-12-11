"""Generate Data/Houses.json from the ResidentialHouses pack's packed house blueprints.

Run headless in an Unreal 5.8 project that contains the full ResidentialHouses pack
(the BPP_* blueprints, not only the meshes). Use a script path without spaces:

  UnrealEditor-Cmd.exe <Project>.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi

Output path: env GLS_HOUSES_OUT (default: ../Data/Houses.json next to this script).
All coordinates are cm in the house actor's frame. Z=0 is the pack's grade (ground outside);
"ground_z" is the ground-floor surface height (10-110 cm; porches/steps lead down to grade).

Per house:
  bounds_min/max  AABB of every part
  doors           [x, y, yaw] exterior entrance/garage door openings
  parts           {mesh, loc, rot[pitch,yaw,roll], scale, door?}  door=true marks door leaves
  spots           open floor points where a 35 cm x 180 cm capsule fits, under a roof
  walls2d         [xmin, ymin, xmax, ymax] exterior ground-floor wall footprints, doorway pieces left out
"""
import unreal, json, re, os, uuid

OUT = os.environ.get('GLS_HOUSES_OUT') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Data', 'Houses.json')
ROOT = '/Game/ResidentialHouses/Blueprints/PackedLevelActors/Houses02/BPP_'
NAMES = ['House0%d' % i for i in range(1, 8)] + ['Garage01', 'Garage02']
LEAF = re.compile(r'^SM_(EntranceDoor|InsideDoor|Door_Bifold|GarageDoor(?!_Track))')
DOORFRAME = re.compile(r'^SM_(EntranceDoor(_02)?|DoorFrame_Entrance(_Back)?|DoorFrame_Garage)$')
EXTWALL = re.compile(r'/Walls/(SM_Outside_(?!Roof|Door|GarageDoor)|SM_Ext_Corner)')

sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
meshes = {}
def mesh(p):
    if p not in meshes: meshes[p] = unreal.load_asset(p)
    return meshes[p]
def r1(v): return round(v, 2)
def xform(pp):
    return unreal.Transform(unreal.Vector(*pp['loc']), unreal.Rotator(roll=pp['rot'][2], pitch=pp['rot'][0], yaw=pp['rot'][1]), unreal.Vector(*pp['scale']))
def corners(pp, flat=False):
    b = mesh(pp['mesh']).get_bounds(); t = xform(pp)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in ((0,) if flat else (-1, 1)):
                yield t.transform_location(unreal.Vector(b.origin.x + sx*b.box_extent.x, b.origin.y + sy*b.box_extent.y, b.origin.z + sz*b.box_extent.z))

# ---------- 1. parts from the blueprints
houses = []
for n in NAMES:
    bp = unreal.load_asset(ROOT + n)
    parts = []
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = SDL.get_object(SDL.get_data(h))
        if not isinstance(o, unreal.StaticMeshComponent) or not o.static_mesh: continue
        ct = unreal.Transform(o.get_editor_property('relative_location'), o.get_editor_property('relative_rotation'), o.get_editor_property('relative_scale3d'))
        ts = [o.get_instance_transform(i, False).multiply(ct) for i in range(o.get_instance_count())] if isinstance(o, unreal.InstancedStaticMeshComponent) else [ct]
        mp = o.static_mesh.get_path_name(); meshes[mp] = o.static_mesh
        for t in ts:
            l = t.translation; r = t.rotation.rotator(); s = t.scale3d
            e = {'mesh': mp, 'loc': [r1(l.x), r1(l.y), r1(l.z)], 'rot': [r1(r.pitch), r1(r.yaw), r1(r.roll)], 'scale': [r1(s.x), r1(s.y), r1(s.z)]}
            if LEAF.match(o.static_mesh.get_name()): e['door'] = True
            parts.append(e)
    lo = [1e9]*3; hi = [-1e9]*3; doors = []
    for pp in parts:
        for w in corners(pp):
            for k, v in enumerate((w.x, w.y, w.z)): lo[k] = min(lo[k], v); hi[k] = max(hi[k], v)
        if DOORFRAME.match(pp['mesh'].split('.')[-1]):
            c = xform(pp).transform_location(mesh(pp['mesh']).get_bounds().origin)
            # Front entrance first (the game turns doors[0] toward the street), then garage, then back doors.
            nm = pp['mesh'].split('.')[-1]
            rank = 2 if 'Back' in nm else 1 if 'Garage' in nm else 0
            if not any(abs(c.x - d[0]) < 60 and abs(c.y - d[1]) < 60 for d in doors):
                doors.append([r1(c.x), r1(c.y), pp['rot'][1], rank])
            else:
                for d in doors:
                    if abs(c.x - d[0]) < 60 and abs(c.y - d[1]) < 60: d[3] = min(d[3], rank)
    doors = [d[:3] for d in sorted(doors, key=lambda d: d[3])]
    houses.append({'name': n, 'bounds_min': [r1(v) for v in lo], 'bounds_max': [r1(v) for v in hi], 'doors': doors, 'parts': parts})

# ---------- 2. spots + walls2d, tracing against the parts in a temp level
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level('/Game/ZZTmp/HouseGen_' + uuid.uuid4().hex[:8])
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
SL = unreal.SystemLibrary
VIS = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
OBJ = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2]
def hitz(x, y, z0, z1):
    h = SL.line_trace_single(world, unreal.Vector(x, y, z0), unreal.Vector(x, y, z1), VIS, True, [], unreal.DrawDebugTrace.NONE, True)
    if not h: return None
    t = h.to_tuple()
    return t[4].z if t[0] else None
for h in houses:
    acts = []
    for pp in h['parts']:
        if pp.get('door'): continue
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*pp['loc']), unreal.Rotator(roll=pp['rot'][2], pitch=pp['rot'][0], yaw=pp['rot'][1]))
        a.set_actor_scale3d(unreal.Vector(*pp['scale']))
        a.static_mesh_component.set_static_mesh(mesh(pp['mesh']))
        a.static_mesh_component.set_collision_profile_name('BlockAll')
        acts.append(a)
    fl = sorted(set(round(pp['loc'][2] / 10) * 10 for pp in h['parts'] if '/Floors/' in pp['mesh']))
    levels = ([fl[0]] + [z for z in fl[1:] if z - fl[0] > 200][:1]) if fl else [0]
    lo, hi = h['bounds_min'], h['bounds_max']
    spots = []; gz = None
    for L in levels:
        cands = []
        x = lo[0] + 60
        while x < hi[0] - 60:
            y = lo[1] + 60
            while y < hi[1] - 60:
                fz = hitz(x, y, L + 150, L - 40)
                if fz is not None and abs(fz - L) < 25 and hitz(x, y, fz + 5, fz + 1200) is not None:
                    if not SL.capsule_overlap_actors(world, unreal.Vector(x, y, fz + 95), 35, 90, OBJ, None, []):
                        cands.append((x, y, fz))
                y += 50
            x += 50
        pick = []
        if cands:
            cx = sum(c[0] for c in cands) / len(cands); cy = sum(c[1] for c in cands) / len(cands)
            pick.append(min(cands, key=lambda c: (c[0]-cx)**2 + (c[1]-cy)**2))
            while len(pick) < min(8 if L == levels[0] else 4, len(cands)):
                pick.append(max(cands, key=lambda c: min((c[0]-p[0])**2 + (c[1]-p[1])**2 for p in pick)))
            if gz is None: gz = min(c[2] for c in cands)
        spots += [[r1(c[0]), r1(c[1]), r1(c[2])] for c in pick]
    h['ground_z'] = r1(gz if gz is not None else levels[0])
    h['spots'] = spots
    walls = []
    for pp in h['parts']:
        if EXTWALL.search(pp['mesh']) and pp['loc'][2] < levels[0] + 150:
            cs = list(corners(pp, flat=True))
            walls.append([r1(min(c.x for c in cs)), r1(min(c.y for c in cs)), r1(max(c.x for c in cs)), r1(max(c.y for c in cs))])
    h['walls2d'] = walls
    for a in acts: a.destroy_actor()
    unreal.log('GLS gen_houses %s: %d parts, %d doors, %d spots, %d walls, ground %.0f' % (h['name'], len(h['parts']), len(h['doors']), len(spots), len(walls), h['ground_z']))

os.makedirs(os.path.dirname(os.path.abspath(OUT)), exist_ok=True)
json.dump({'houses': houses}, open(OUT, 'w'), indent=1)
unreal.log('GLS gen_houses wrote %s' % os.path.abspath(OUT))

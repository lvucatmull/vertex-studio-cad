"""Independent Blender importer comparison of both selections from one GLB."""
import bpy, json, os, sys, math
from mathutils import Vector
from mathutils.kdtree import KDTree
root=os.path.abspath(sys.argv[sys.argv.index('--')+1]);out=os.path.join(root,'deliverables/multiclip/gait')
def samples(path,clip=None):
 bpy.ops.wm.read_factory_settings(use_empty=True);bpy.context.scene.render.fps=24;bpy.ops.import_scene.gltf(filepath=path)
 if clip:
  for obj in bpy.context.scene.objects:
   if obj.type=='ARMATURE':
    for bone in obj.pose.bones:bone.location=(0,0,0);bone.rotation_quaternion=(1,0,0,0);bone.scale=(1,1,1)
   ad=obj.animation_data
   if ad:
    ad.action=None
    for track in ad.nla_tracks:
     track.mute=True
     if track.name==clip:
      strip=track.strips[0];ad.action=strip.action;ad.action_slot=strip.action_slot
 result=[];feet=[]
 for f in range(49):
  bpy.context.scene.frame_set(f);deps=bpy.context.evaluated_depsgraph_get();verts=[];foot={}
  for obj in bpy.context.scene.objects:
   if obj.type!='MESH' or not any(m.type=='ARMATURE' for m in obj.modifiers):continue
   evaluated=obj.evaluated_get(deps);mesh=evaluated.to_mesh()
   groups={g.index:g.name for g in obj.vertex_groups}
   for v in mesh.vertices:
    owned=[groups[g.group] for g in v.groups if g.weight>.01]
    if not clip and not any('walk-run-character:' in n for n in owned):continue
    co=tuple(evaluated.matrix_world@v.co);verts.append(co)
    for side in ['L','R']:
     if any(n.endswith(side+'Foot') for n in owned):foot.setdefault(side,[]).append(co)
   evaluated.to_mesh_clear()
  result.append(verts);feet.append({side:min(v[2] for v in points) for side,points in foot.items()})
 return result,feet
all_samples={};proof=[]
for clip in ['Walk','Run']:
 source,feet=samples(os.path.join(root,'tests/fixtures/import/walk-run-character.glb'),clip);target,_=samples(os.path.join(out,clip.lower()+'.glb'));maximum=0
 for a,b in zip(source,target):
  assert a and b
  for first,second in [(a,b),(b,a)]:
   tree=KDTree(len(second))
   for i,v in enumerate(second):tree.insert(v,i)
   tree.balance()
   for v in first:maximum=max(maximum,tree.find(v)[2])
 assert maximum<2e-4,(clip,maximum)
 all_samples[clip]=source
 flight=sum(min(p.values())>.05 for p in feet)
 assert (flight==0 if clip=='Walk' else flight>0)
 proof.append(dict(clip=clip,frames=49,maximumDistance=maximum,tolerance=2e-4,sourceVertices=len(source[0]),exportVertices=len(target[0]),bothFeetAbove5cmFrames=flight,maximumBothFeetClearance=max(min(p.values()) for p in feet),feet=feet))
 bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out,clip.lower()+'-verified.blend'))
# Different vertex poses throughout the interval, not renamed copies.
differences=[max((Vector(a)-Vector(b)).length for a,b in zip(all_samples['Walk'][f],all_samples['Run'][f])) for f in range(49)]
assert max(differences)>.4
with open(os.path.join(out,'blender-comparison.json'),'w') as f:json.dump(dict(blender=bpy.app.version_string,clips=proof,maximumWalkRunPoseDifference=max(differences),sameSourceFile=True),f,indent=2)
print('PASS independent Walk/Run source versus selected exports',[(p['clip'],p['maximumDistance']) for p in proof])

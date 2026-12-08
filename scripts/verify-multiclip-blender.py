import bpy, json, os, sys
from mathutils import Vector
root=os.path.abspath(sys.argv[sys.argv.index('--')+1]);out=os.path.join(root,'deliverables/multiclip')
def samples(file,frames,clip=None):
 bpy.ops.wm.read_factory_settings(use_empty=True);bpy.context.scene.render.fps=24;bpy.ops.import_scene.gltf(filepath=file)
 if clip is not None:
  # Activate only the chosen imported action/slot and mute all NLA tracks.
  # Reset importer-evaluated pose values to avoid carrying another clips
  # unanimated channels into this independent source comparison.
  for obj in bpy.context.scene.objects:
   if obj.type=="ARMATURE":
    for bone in obj.pose.bones:bone.location=(0,0,0);bone.rotation_quaternion=(1,0,0,0);bone.scale=(1,1,1)
   ad=obj.animation_data
   if ad:
    ad.action=None
    for track in ad.nla_tracks:
     track.mute=True
     if track.name==clip:
      strip=track.strips[0];ad.action=strip.action;ad.action_slot=strip.action_slot
 result=[]
 for frame in range(frames):
  bpy.context.scene.frame_set(frame);deps=bpy.context.evaluated_depsgraph_get();verts=[]
  for obj in bpy.context.scene.objects:
   if obj.type!='MESH' or not any(m.type=='ARMATURE' for m in obj.modifiers):continue
   evaluated=obj.evaluated_get(deps);mesh=evaluated.to_mesh();verts.extend(tuple(evaluated.matrix_world@v.co) for v in mesh.vertices);evaluated.to_mesh_clear()
  result.append(verts)
 return result
proof=[]
for index,(clip,frames) in enumerate([('Reach',25),('Turn',49)]):
 source=samples(os.path.join(root,'tests/fixtures/import/weighted-multiclip.glb'),frames,clip)
 target=samples(os.path.join(out,'multiclip-'+str(index)+'.glb'),frames)
 maximum=0
 for a,b in zip(source,target):
  assert len(a)==len(b)==3
  for first,second in [(a,b),(b,a)]:
   for v in first:maximum=max(maximum,min((Vector(v)-Vector(w)).length for w in second))
 assert maximum<2e-4,(clip,maximum,source[0],target[0],source[-1],target[-1])
 assert any((Vector(a)-Vector(b)).length>.1 for a,b in zip(target[0],target[-1])),clip
 bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out,clip.lower()+'-verified.blend'))
 proof.append(dict(clip=clip,frames=frames,maximumDistance=maximum,tolerance=2e-4,independentPlayback=True))
with open(os.path.join(out,'blender-proof.json'),'w') as f:json.dump(dict(blender=bpy.app.version_string,clips=proof),f,indent=2)
print('PASS Blender independent multiclip playback',proof)

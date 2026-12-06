import bpy, json, os, sys, math
from mathutils import Vector
root=os.path.abspath(sys.argv[sys.argv.index("--")+1]); proof=os.path.join(root,"deliverables/launch");os.makedirs(proof,exist_ok=True)
def samples(file):
 bpy.ops.wm.read_factory_settings(use_empty=True);bpy.context.scene.render.fps=24;bpy.ops.import_scene.gltf(filepath=file)
 result=[]
 for f in range(25):
  bpy.context.scene.frame_set(f);deps=bpy.context.evaluated_depsgraph_get();verts=[]
  for obj in bpy.context.scene.objects:
   if obj.type!="MESH" or not any(m.type=="ARMATURE" for m in obj.modifiers): continue
   evaluated=obj.evaluated_get(deps);mesh=evaluated.to_mesh()
   for v in mesh.vertices:verts.append(tuple(evaluated.matrix_world@v.co))
   evaluated.to_mesh_clear()
  result.append(verts)
 return result
source=samples(os.path.join(root,"tests/fixtures/import/weighted-character.glb"));target=samples(os.path.join(proof,"weighted-isolated.glb"));maximum=0
for f,(a,b) in enumerate(zip(source,target)):
 assert len(a)==3 and len(b)==3,(f,len(a),len(b))
 for v in a:maximum=max(maximum,min((Vector(v)-Vector(w)).length for w in b))
 for v in b:maximum=max(maximum,min((Vector(v)-Vector(w)).length for w in a))
assert maximum<2e-4,maximum
bpy.context.scene.frame_end=96;bpy.ops.wm.save_as_mainfile(filepath=os.path.join(proof,"weighted-verified.blend"))
with open(os.path.join(proof,"blender-rig-proof.json"),"w") as file:json.dump({"blender":bpy.app.version_string,"frames":25,"allVertices":True,"maximumDistance":maximum,"tolerance":2e-4,"source":"weighted-character.glb","roundtrip":"weighted-isolated.glb"},file,indent=2)
print("PASS real Blender source vs Studio roundtrip",maximum)

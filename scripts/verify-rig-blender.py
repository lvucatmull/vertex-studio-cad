import bpy, json, os, sys, math
from mathutils import Vector
from mathutils.kdtree import KDTree
root=os.path.abspath(sys.argv[sys.argv.index("--")+1]); proof=os.path.join(root,"deliverables/launch");os.makedirs(proof,exist_ok=True)
def samples(file,frames=25):
 bpy.ops.wm.read_factory_settings(use_empty=True);bpy.context.scene.render.fps=24;bpy.ops.import_scene.gltf(filepath=file)
 result=[]
 for f in range(frames):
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

humanSource=samples(os.path.join(root,"public/assets/meshes/portfolio-human-rigged.glb"),97);humanTarget=samples(os.path.join(proof,"human-isolated.glb"),97);maximum=0
for a,b in zip(humanSource,humanTarget):
 for first,second in [(a,b),(b,a)]:
  tree=KDTree(len(second))
  for i,v in enumerate(second):tree.insert(v,i)
  tree.balance()
  for v in first:maximum=max(maximum,tree.find(v)[2])
assert maximum<2e-4,maximum
with open(os.path.join(proof,"blender-human-proof.json"),"w") as file:json.dump({"blender":bpy.app.version_string,"frames":97,"sourceVertices":len(humanSource[0]),"roundtripVertices":len(humanTarget[0]),"allVerticesBidirectional":True,"maximumDistance":maximum,"tolerance":2e-4,"materialLoss":"Explicit PBR factor to matte conversion"},file,indent=2)
print("PASS real humanoid GLB roundtrip",maximum)

# Presentation of the actual reimported humanoid; camera is added for evidence only.
bpy.context.scene.frame_set(48);scene=bpy.context.scene;scene.frame_start=0;scene.frame_end=96
lo=Vector(tuple(min(v[a] for v in humanTarget[48]) for a in range(3)));hi=Vector(tuple(max(v[a] for v in humanTarget[48]) for a in range(3)));center=(lo+hi)*.5
camera_data=bpy.data.cameras.new("Evidence Camera");camera=bpy.data.objects.new("Evidence Camera",camera_data);scene.collection.objects.link(camera);camera.location=center+Vector((4,-7,3));camera.rotation_euler=(center-camera.location).to_track_quat("-Z","Y").to_euler();camera_data.type="ORTHO";camera_data.ortho_scale=max(hi-lo)*1.5;scene.camera=camera
scene.render.engine="BLENDER_WORKBENCH";scene.display.shading.light="STUDIO";scene.display.shading.color_type="MATERIAL";scene.display.shading.show_shadows=True;scene.render.resolution_x=600;scene.render.resolution_y=600;scene.render.resolution_percentage=100;scene.render.image_settings.file_format="PNG";scene.render.filepath=os.path.join(proof,"human-blender-source49.png");bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(proof,"human-verified.blend"))

"""Run with official Blender --background --python this-file -- OUTPUT_DIR.
Uses only Blender's bundled glTF importer, never a custom glTF evaluator.
"""
import bpy, json, sys, os, math, hashlib
from mathutils import Matrix, Vector, kdtree
root=os.path.abspath(sys.argv[sys.argv.index('--')+1])
C=Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
def vec(p): return C.to_3x3()@Vector(p)
def err(a,b): return (a-b).length
reports=[]
for name in ['lamp','lamp-prop']:
 bpy.ops.wm.read_factory_settings(use_empty=True)
 expected=json.load(open(os.path.join(root,name+'-expected.json')))
 scene=bpy.context.scene;scene.render.fps=expected['fps'];scene.render.fps_base=1
 bpy.ops.import_scene.gltf(filepath=os.path.join(root,name+'.glb'))
 arm=next(o for o in scene.objects if o.type=='ARMATURE')
 meshes=[o for o in scene.objects if o.type=='MESH' and any(m.type=='ARMATURE' for m in o.modifiers)];cameras=[o for o in scene.objects if o.type=='CAMERA']
 for action in bpy.data.actions:
  for layer in action.layers:
   for strip in layer.strips:
    for bag in strip.channelbags:
     for curve in bag.fcurves:
      for key in curve.keyframe_points:
       key.co.x+=1;key.handle_left.x+=1;key.handle_right.x+=1
 scene.frame_start=1;scene.frame_end=expected['end'];scene.camera=cameras[0]
 report={'name':name,'glbSha256':hashlib.sha256(open(os.path.join(root,name+'.glb'),'rb').read()).hexdigest(),'blender':bpy.app.version_string,'fps':scene.render.fps,'sourceFrames':expected['end'],'durationSeconds':expected['end']/expected['fps'],'frameRule':'source frame 1 = glTF t=0 = Blender frame 1; hold endpoint at 289 is outside playback 1..288','frames':[]}
 def evaluated_points():
  points=[];dg=bpy.context.evaluated_depsgraph_get()
  for obj in meshes:
   evaluated=obj.evaluated_get(dg);mesh=evaluated.to_mesh()
   points.extend(evaluated.matrix_world@v.co for v in mesh.vertices)
   evaluated.to_mesh_clear()
  return points
 for row in expected['frames']:
  f=row['frame'];scene.frame_set(f);bpy.context.view_layer.update()
  joints=[]
  for i,joint in enumerate(expected['names']):
   if joint in arm.pose.bones:actual=arm.matrix_world@arm.pose.bones[joint].head
   else:actual=scene.objects[joint].matrix_world.translation
   joints.append(err(actual,vec(row['joints'][i])))
  skinMatrixError=0
  for i,joint in enumerate(expected['names']):
   b=arm.pose.bones[joint];actual=arm.matrix_world@b.matrix@b.bone.matrix_local.inverted()@arm.matrix_world.inverted()
   m=row['skins'][i];source=Matrix(tuple(tuple(m[c*4+r] for c in range(4)) for r in range(4)));target=C@source@C.inverted()
   skinMatrixError=max(skinMatrixError,max(abs(actual[r][c]-target[r][c]) for r in range(4) for c in range(4)))
  cameraError=0
  for i,m in enumerate(row['cameras']):
   source=Matrix(tuple(tuple(m[c*4+r] for c in range(4)) for r in range(4)))
   target=C@source
   cameraError=max(cameraError,max(abs(cameras[i].matrix_world[r][c]-target[r][c]) for r in range(4) for c in range(4)))
  points=evaluated_points();tree=kdtree.KDTree(len(points))
  for i,p in enumerate(points):tree.insert(p,i)
  tree.balance()
  probes=max(tree.find(vec(p['position']))[2] for p in row['probes'])
  record={'frame':f,'jointMax':max(joints),'jointSkinMatrixMax':skinMatrixError,'cameraMatrixMax':cameraError,'skinProbeMax':probes}
  if 'positions' in row:
   p=row['positions'];source=[vec(p[i:i+3]) for i in range(0,len(p),3)]
   sourceTree=kdtree.KDTree(len(source))
   for i,v in enumerate(source):sourceTree.insert(v,i)
   sourceTree.balance()
   record['fullMeshHausdorff']=max(max(tree.find(v)[2] for v in source),max(sourceTree.find(v)[2] for v in points))
  report['frames'].append(record)
 report['maxJointSkinMatrixError']=max(r['jointSkinMatrixMax'] for r in report['frames']);report['maxJointError']=max(r['jointMax'] for r in report['frames']);report['maxCameraMatrixError']=max(r['cameraMatrixMax'] for r in report['frames']);report['maxSkinProbeError']=max(r['skinProbeMax'] for r in report['frames']);report['maxFullMeshHausdorff']=max(r.get('fullMeshHausdorff',0) for r in report['frames'])
 # Separate validation presentation: lights/floor are deliberately not claimed as GLB contents.
 scene.world=bpy.data.worlds.new('Validation world');scene.world.use_nodes=True;scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.52,.62,.78,1);scene.world.node_tree.nodes['Background'].inputs[1].default_value=.35
 bpy.ops.object.light_add(type='AREA',location=(-3,-4,7));bpy.context.object.data.energy=500;bpy.context.object.data.shape='DISK';bpy.context.object.data.size=5
 bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.025));floor=bpy.context.object;floor.name='Validation floor (not exported)';mat=bpy.data.materials.new('Validation ground');mat.diffuse_color=(.62,.67,.8,1);floor.data.materials.append(mat)
 scene.render.engine='CYCLES';scene.cycles.samples=16;scene.render.resolution_x=960;scene.render.resolution_y=540;scene.render.resolution_percentage=100
 scene.view_settings.view_transform='AgX'
 for f,label in [(142,'jump'),(166,'landing'),(288,'gaze')]:
  scene.frame_set(f);scene.render.filepath=os.path.join(root,name+'-'+label+'.png');bpy.ops.render.render(write_still=True)
 scene.frame_set(1)
 for screen in bpy.data.screens:
  for area in screen.areas:
   if area.type=='VIEW_3D':area.spaces.active.region_3d.view_perspective='CAMERA'
 bpy.ops.wm.save_as_mainfile(filepath=os.path.join(root,name+'-verified.blend'))
 report['passed']=max(report['maxJointSkinMatrixError'],report['maxJointError'],report['maxCameraMatrixError'],report['maxSkinProbeError'],report['maxFullMeshHausdorff'])<.0002
 json.dump(report,open(os.path.join(root,name+'-blender-proof.json'),'w'),indent=2);reports.append(report)
json.dump([{k:v for k,v in r.items() if k!='frames'} for r in reports],open(os.path.join(root,'blender-summary.json'),'w'),indent=2)
assert all(r['passed'] for r in reports), 'Blender numeric parity failed; inspect proof JSON'

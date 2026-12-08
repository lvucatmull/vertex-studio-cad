"""Original low-poly character and two physically distinct in-place gait cycles.
All geometry and motion are authored here; CC0, no third-party assets.
Blender --background --python scripts/generate-walk-run.py -- <repository>
"""
import bpy, math, os, sys
from mathutils import Vector, Matrix
root=os.path.abspath(sys.argv[sys.argv.index('--')+1]);directory=os.path.join(root,'tests/fixtures/import')
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene;scene.render.fps=24
arm=bpy.data.armatures.new('OriginalGaitRig');rig=bpy.data.objects.new('GaitCharacter',arm);scene.collection.objects.link(rig);bpy.context.view_layer.objects.active=rig;rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bones={}
def bone(name,a,b,parent=None):
 e=arm.edit_bones.new(name);e.head=a;e.tail=b
 if parent:e.parent=arm.edit_bones[parent]
 bones[name]=(Vector(a),Vector(b))
bone('Hips',(3,0,.96),(3,0,1.15))
bone('Torso',(3,0,1.15),(3,0,1.62),'Hips');bone('Head',(3,0,1.62),(3,0,1.94),'Torso')
for side,x in [('L',2.84),('R',3.16)]:
 bone(side+'Thigh',(x,0,.96),(x,0,.50),'Hips');bone(side+'Shin',(x,0,.50),(x,0,.08),side+'Thigh');bone(side+'Foot',(x,0,.08),(x,.23,.08),side+'Shin')
 sx=2.67 if side=='L' else 3.33
 bone(side+'UpperArm',(sx,0,1.54),(sx,0,1.20),'Torso');bone(side+'Forearm',(sx,0,1.20),(sx,0,.90),side+'UpperArm')
bpy.ops.object.mode_set(mode='OBJECT');parts=[]
for name,(a,b) in bones.items():
 bpy.ops.mesh.primitive_cube_add(size=1,location=(a+b)/2);obj=bpy.context.object;obj.name=name+'Mesh';obj.rotation_mode='QUATERNION';obj.rotation_quaternion=(b-a).to_track_quat('Z','Y')
 width=.14 if 'Thigh' in name else .105 if ('Shin' in name or 'Arm' in name) else .17
 obj.scale=(.48,.23,(b-a).length) if name=='Torso' else (.24,.23,.28) if name=='Head' else (.24,.2,.16) if name=='Hips' else (width,width,(b-a).length)
 bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
 group=obj.vertex_groups.new(name=name);group.add(list(range(len(obj.data.vertices))),1,'REPLACE')
 mat=bpy.data.materials.get('Warm') if 'L' in name else bpy.data.materials.get('Cool')
 if not mat:
  mat=bpy.data.materials.new('Warm' if 'L' in name else 'Cool');mat.diffuse_color=(.95,.38,.06,1) if 'L' in name else (.04,.5,.75,1);mat.use_nodes=True;bs=mat.node_tree.nodes.get('Principled BSDF');bs.inputs['Base Color'].default_value=mat.diffuse_color;bs.inputs['Metallic'].default_value=0;bs.inputs['Roughness'].default_value=1
 obj.data.materials.append(mat);parts.append(obj)
bpy.ops.object.select_all(action='DESELECT')
for obj in parts:obj.select_set(True)
bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();mesh=bpy.context.object;mesh.name='Original CC0 Gait Character';mod=mesh.modifiers.new('Skin','ARMATURE');mod.object=rig;mesh.parent=rig
def pose_segment(name,a,b):
 p=rig.pose.bones[name];q=(Vector(b)-Vector(a)).to_track_quat('Y','Z');p.matrix=Matrix.LocRotScale(Vector(a),q,Vector((1,1,1)));bpy.context.view_layer.update()
for clip,period,duty,stride,lift in [('Walk',24,.62,.28,.14),('Run',16,.36,.44,.29)]:
 rig.animation_data_create();rig.animation_data.action=bpy.data.actions.new(clip)
 for f in range(49):
  phase=f/period;z=.96+.018*math.cos(phase*4*math.pi) if clip=='Walk' else .90+.10*(1-math.cos(phase*4*math.pi))
  lean=.04 if clip=='Walk' else .15
  pose_segment('Hips',(3,0,z),(3,0,z+.19));pose_segment('Torso',(3,0,z+.19),(3,lean,z+.66));pose_segment('Head',(3,lean,z+.66),(3,lean,z+.98))
  for side,x,offset in [('L',2.84,0),('R',3.16,.5)]:
   p=(phase+offset)%1
   y=stride*(1-2*p/duty) if p<duty else -stride*math.cos(math.pi*(p-duty)/(1-duty))
   ankle_z=.08 if p<duty else .08+lift*math.sin(math.pi*(p-duty)/(1-duty))
   hip=Vector((x,0,z));ankle=Vector((x,y,ankle_z));delta=ankle-hip;distance=delta.length;length=.46
   if distance>2*length:ankle=hip+delta.normalized()*(2*length-.001);delta=ankle-hip;distance=delta.length
   mid=(hip+ankle)/2;perp=Vector((0,-delta.z,delta.y)).normalized();knee=mid+perp*math.sqrt(max(0,length*length-distance*distance/4))
   pose_segment(side+'Thigh',hip,knee);pose_segment(side+'Shin',knee,ankle);pose_segment(side+'Foot',ankle,ankle+Vector((0,.23,0)))
   sx=2.67 if side=='L' else 3.33;angle=-math.sin(2*math.pi*(phase+offset))*(.42 if clip=='Walk' else .9);shoulder=Vector((sx,lean,z+.58));elbow=shoulder+Vector((0,.34*math.sin(angle),-.34*math.cos(angle)));bend=.18 if clip=='Walk' else 1.15;hand=elbow+Vector((0,.30*math.sin(angle+bend),-.30*math.cos(angle+bend)))
   pose_segment(side+'UpperArm',shoulder,elbow);pose_segment(side+'Forearm',elbow,hand)
  for p in rig.pose.bones:
   p.rotation_mode='QUATERNION'
   for prop in ['location','rotation_quaternion','scale']:p.keyframe_insert(data_path=prop,frame=f,group=p.name)
 action=rig.animation_data.action
 for layer in action.layers:
  for strip in layer.strips:
   for bag in strip.channelbags:
    for curve in bag.fcurves:
     for key in curve.keyframe_points:key.interpolation='LINEAR'
 track=rig.animation_data.nla_tracks.new();track.name=clip;track.strips.new(clip,0,action);rig.animation_data.action=None
scene.frame_start=0;scene.frame_end=48
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.gltf(filepath=os.path.join(directory,'walk-run-character.glb'),export_format='GLB',export_animations=True,export_animation_mode='NLA_TRACKS',export_force_sampling=True,export_frame_range=True,export_materials='EXPORT',export_cameras=False,export_lights=False)
print('Created original CC0 Walk/Run character')

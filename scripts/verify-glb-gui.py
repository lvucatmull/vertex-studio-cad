"""Visible Blender instance: default importer + actual animation_play events.
No scripted frame iteration. Leaves the final window open at source frame 288.
"""
import bpy, json, sys, os, time, hashlib
root=os.path.abspath(sys.argv[sys.argv.index('--')+1])
bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
scene=bpy.context.scene;scene.render.fps=24;scene.render.fps_base=1
bpy.ops.import_scene.gltf(filepath=os.path.join(root,'lamp.glb'))
for action in bpy.data.actions:
 for layer in action.layers:
  for strip in layer.strips:
   for bag in strip.channelbags:
    for curve in bag.fcurves:
     for key in curve.keyframe_points:
      key.co.x+=1;key.handle_left.x+=1;key.handle_right.x+=1
scene.frame_start=1;scene.frame_end=288;scene.sync_mode='NONE'
scene.camera=next(o for o in scene.objects if o.type=='CAMERA')
scene.frame_set(1)
for obj in scene.objects:obj.select_set(False)
for screen in bpy.data.screens:
 for area in screen.areas:
  if area.type=='VIEW_3D':
   space=area.spaces.active;space.region_3d.view_perspective='CAMERA';space.overlay.show_overlays=False;space.shading.type='SOLID';space.shading.light='STUDIO';space.shading.color_type='MATERIAL';space.region_3d.view_camera_zoom=8
events=[];started=0;stopped=False;pending=[]
log=os.path.join(root,'gui-playback-events.json')
def save():
 json.dump({'glbSha256':hashlib.sha256(open(os.path.join(root,'lamp.glb'),'rb').read()).hexdigest(),'blender':bpy.app.version_string,'method':'bpy.ops.screen.animation_play normal GUI playback, sync NONE, frame_change_post events; no frame_set iteration','fps':24,'start':1,'end':288,'events':events,'stopped':stopped,'currentFrame':scene.frame_current,'animationPlaying':bool(bpy.context.screen and bpy.context.screen.is_animation_playing)},open(log,'w'),indent=2)
def changed(s,*args):
 global stopped
 if not started:return
 f=s.frame_current;events.append({'frame':f,'elapsed':time.monotonic()-started,'playing':bool(bpy.context.screen and bpy.context.screen.is_animation_playing)})
 if f in (126,142,166,205,288):pending.append(f)
 if f==288:
  bpy.ops.screen.animation_cancel(restore_frame=False);stopped=True
 save()
bpy.app.handlers.frame_change_post.append(changed)
def tick():
 if pending:
  f=pending.pop(0)
  bpy.ops.screen.screenshot(filepath=os.path.join(root,'gui-playback-near-'+str(f)+'.png'))
 if stopped:
  bpy.ops.wm.save_as_mainfile(filepath=os.path.join(root,'lamp-gui-played.blend'))
  save();return None
 return .005
def start():
 global started
 started=time.monotonic();events.append({'frame':1,'elapsed':0,'playing':False});bpy.ops.screen.screenshot(filepath=os.path.join(root,'gui-start.png'));bpy.ops.screen.animation_play();save();bpy.app.timers.register(tick,first_interval=.005);return None
bpy.app.timers.register(start,first_interval=3)

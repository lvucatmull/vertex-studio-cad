"""Run inside a separate Blender GUI instance, never the owner's document.
Uses the standard Timeline Play operator and real frame_change_post callbacks.
No frame_set loop or offscreen rendering is used for playback evidence.
"""
import bpy, json, sys, os, time, hashlib
sys.stdout=open("/private/tmp/studio-gait-gui-python.log","w",buffering=1);sys.stderr=sys.stdout
print("GUI script started",bpy.context.window)
bpy.context.preferences.view.show_splash=False
from mathutils import Vector, Quaternion
root=os.path.abspath(sys.argv[sys.argv.index('--')+1]);out=os.path.join(root,'deliverables/multiclip/gait');os.makedirs(out,exist_ok=True)
events={};index=0;started=0;pending=[];finished=False;clip='Walk'
def save():
 data=dict(blender=bpy.app.version_string,method='GUI Timeline Play operator bpy.ops.screen.animation_play; real frame_change_post; sync NONE; no frame_set iteration',fps=24,start=0,end=48,clips=events,finished=finished,animationPlaying=bool(bpy.context.screen and bpy.context.screen.is_animation_playing))
 with open(os.path.join(out,'gui-playback-events.json'),'w') as f:json.dump(data,f,indent=2)
def load():
 global started,clip
 # Warm the GUI with Walk once, then record Run and repeat Walk.
 clip=['Walk','Run','Walk'][index];scene=bpy.context.scene
 for obj in list(scene.objects):bpy.data.objects.remove(obj,do_unlink=True)
 scene.name='Studio '+clip+' selected export GUI proof';scene.render.fps=24;scene.sync_mode='NONE';scene.frame_start=0;scene.frame_end=48
 file=os.path.join(out,clip.lower()+'.glb');bpy.ops.import_scene.gltf(filepath=file);scene.frame_set(0)
 # Non-destructive display mask isolates the added character from the existing
 # static robot shot. The imported GLB, rig, weights, keys and pose stay intact.
 for obj in scene.objects:
  if obj.type!='MESH':continue
  groups={g.index:g.name for g in obj.vertex_groups};ids=[v.index for v in obj.data.vertices if any('walk-run-character:' in groups[g.group] and g.weight>.01 for g in v.groups)]
  if ids:
   group=obj.vertex_groups.new(name='EvidenceCharacterOnly');group.add(ids,1,'REPLACE');mask=obj.modifiers.new('Display imported character only','MASK');mask.vertex_group=group.name
 bpy.ops.mesh.primitive_plane_add(size=3,location=(3,0,-.006));bpy.context.object.name='Evidence ground (display only)'

 for screen in [bpy.context.screen]:
  for area in screen.areas:
   if area.type=="CONSOLE":area.type="VIEW_3D"
 for obj in scene.objects:obj.select_set(False)
 events[clip]=dict(glbSha256=hashlib.sha256(open(file,'rb').read()).hexdigest(),frames=[],screenshots=[])
 started=0
 bpy.app.timers.register(start,first_interval=1)
def changed(scene,*args):
 global finished
 if not started:return
 f=scene.frame_current;playing=bpy.context.screen.is_animation_playing
 events[clip]['frames'].append(dict(frame=f,elapsed=time.monotonic()-started,playing=playing))
 if f in [6,7,12,18,24,36,48]:pending.append((clip,f))
 if f==48:
  bpy.ops.screen.animation_cancel(restore_frame=False);events[clip]['endReached']=True;events[clip]['stoppedAt']=scene.frame_current
 save()
def tick():
 global index,finished,started
 if pending:
  c,f=pending.pop(0)
  for area in bpy.context.screen.areas:area.tag_redraw()
  bpy.ops.wm.redraw_timer(type='DRAW_WIN_SWAP',iterations=2);file=os.path.join(out,c.lower()+'-gui-near-'+str(f)+'.png');bpy.ops.screen.screenshot(filepath=file);events[c]['screenshots'].append(dict(requestedFrame=f,capturedFrame=bpy.context.scene.frame_current,file=file));save()
 if started and events[clip].get('endReached') and not pending:
  started=0
  if index<2:index+=1;load()
  else:
   finished=True;bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out,'walk-run-gui-played.blend'));save();return None
 return .005
def start():
 global started
 for screen in [bpy.context.screen]:
  for area in screen.areas:
   if area.type=='VIEW_3D' and hasattr(area.spaces.active,'region_3d'):
    space=area.spaces.active;space.region_3d.view_location=Vector((3,0,1));space.region_3d.view_distance=3.1;space.region_3d.view_perspective='ORTHO';space.region_3d.view_rotation=Vector((-1,-.25,-.1)).to_track_quat('-Z','Y');space.overlay.show_overlays=False;space.shading.type='SOLID';space.shading.light='STUDIO';space.shading.color_type='VERTEX'
 bpy.ops.wm.redraw_timer(type='DRAW_WIN_SWAP',iterations=2);bpy.ops.screen.screenshot(filepath=os.path.join(out,clip.lower()+'-gui-start.png'));started=time.monotonic();events[clip]['frames'].append(dict(frame=0,elapsed=0,playing=False));bpy.ops.screen.animation_play();save();return None
bpy.app.handlers.frame_change_post.append(changed);bpy.app.timers.register(load,first_interval=1);bpy.app.timers.register(tick,first_interval=.01)

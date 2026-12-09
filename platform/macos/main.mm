#include "../../native/editor/editor.hpp"
#include "../../native/editor/theme.hpp"
#include "../../native/core/export.hpp"
#include "../../native/core/glb.hpp"
#include "imgui_internal.h"
#include "imgui.h"
#include "imgui_impl_metal.h"
#include "imgui_impl_osx.h"
#import <AVFoundation/AVFoundation.h>
#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <filesystem>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <map>
static studio::Engine engine;
static std::unique_ptr<studio::Editor> editor;
#include "editor_chrome.mm"
static std::string output_directory, project_path, recovery_path;
static bool look_through_render_camera = false;
static bool self_test = false, exporting = false, menu_test_save=false;
static bool document_open_test=false;
static std::string opened_project, open_backup, file_open_test_path;
static studio::Json open_events=studio::Json::array();
static bool export_only_test=false;
static std::optional<studio::ExportSequence> export_sequence;
static std::optional<studio::Document> export_original;
static bool export_original_playing=false;
static studio::Json export_trace;
static std::string export_target,export_partial;
static id<MTLTexture> scene_texture;
static int scene_width=1280,scene_height=720;
static ImVec2 simulated_position{-100, -100};
static bool simulated_down = false, simulated_focus = true;
static int export_frame = 1;
static float original_frame = 1;
static id<MTLDevice> metal_device;
#include "raytrace.hpp"
static std::chrono::steady_clock::time_point export_started;
static AVAssetWriter *writer;
static AVAssetWriterInput *video_input;
static AVAssetWriterInputPixelBufferAdaptor *pixel_adaptor;
static std::string capture_path;
static void save_png(id<MTLTexture> texture, const std::string &path) {
  int w = texture.width, h = texture.height;
  std::vector<unsigned char> bgra(w * h * 4);
  [texture getBytes:bgra.data()
        bytesPerRow:w * 4
         fromRegion:MTLRegionMake2D(0, 0, w, h)
        mipmapLevel:0];
  NSBitmapImageRep *bitmap =
      [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil
                                              pixelsWide:w
                                              pixelsHigh:h
                                           bitsPerSample:8
                                         samplesPerPixel:4
                                                hasAlpha:YES
                                                isPlanar:NO
                                          colorSpaceName:NSDeviceRGBColorSpace
                                             bytesPerRow:w * 4
                                            bitsPerPixel:32];
  auto *rgba = bitmap.bitmapData;
  for (int i = 0; i < w * h; i++) {
    rgba[i * 4] = bgra[i * 4 + 2];
    rgba[i * 4 + 1] = bgra[i * 4 + 1];
    rgba[i * 4 + 2] = bgra[i * 4];
    rgba[i * 4 + 3] = 255;
  }
  [[bitmap representationUsingType:NSBitmapImageFileTypePNG
                        properties:@{}] writeToFile:@(path.c_str()) atomically:YES];
}
static std::string read_text(const std::string &path) {
  std::ifstream f(path);
  return {std::istreambuf_iterator<char>(f), {}};
}
static void write_text(const std::string &path, const std::string &text) {
  std::ofstream stream(path);
  stream << text;
  stream.close();
  if(!stream)throw std::runtime_error("Cannot write " + path);
}
// Launch Services and File > Open share validation and preserve the current
// document before replacing it. Never overwrite the ordinary recovery file.
static bool open_project(const std::string &path, const char *source) {
  bool accepted=false;
  try {
    if(!editor->edit_available() || exporting)throw std::runtime_error("Finish the current edit or export before opening a shot");
    if(!engine.document.draft.empty())throw std::runtime_error("Record or revert unrecorded pose channels before opening a shot");
    if(!path.ends_with(".animation.json"))throw std::runtime_error("Open an .animation.json shot here; play MOV video in QuickTime Player");
    auto data=studio::Json::parse(read_text(path));
    auto model=data.at("model").get<std::string>();
    if(model!="portfolio-human-rigged"&&model!="industrial-robot-arm-rigged"&&model!="lamp-stage-rigged")throw std::runtime_error("Unsupported model");
    // Validate against the incoming model before changing any editor state.
    studio::AssetData next;next.load(editor->assets+"/"+model+".glb");
    studio::Document candidate;candidate.model=model;candidate.initialize(next.joints);candidate.vertex_count=int(next.rest.size()/3);candidate.load(data);next.pose(candidate);
    auto directory=std::filesystem::path(recovery_path).parent_path()/"before-open";
    std::filesystem::create_directories(directory);
    auto backup=(directory/(std::string(NSUUID.UUID.UUIDString.UTF8String)+".animation.json")).string();
    write_text(backup,engine.document.save().dump(2));
    editor->load_project(data);
    opened_project=path;open_backup=backup;project_path=path;
    if(look_through_render_camera&&!engine.document.cameras.empty())editor->view_camera=engine.document.render_camera;
    editor->status="Opened "+path+" (previous shot backed up)";
    accepted=true;
  }catch(const std::exception &e){editor->status=e.what();}
  if(document_open_test){open_events.push_back({{"path",path},{"source",source},{"accepted",accepted},{"status",editor->status},{"backup",open_backup},{"name",engine.document.name}});write_text(output_directory+"/document-open-events.json",open_events.dump(2));}
  return accepted;
}
@interface StudioAppDelegate : NSObject <NSApplicationDelegate>
@end
@implementation StudioAppDelegate
- (void)application:(NSApplication *)application openFiles:(NSArray<NSString *> *)paths {
  bool ok=true;
  // A single editor window cannot safely replace several requested documents.
  if(paths.count!=1){editor->status="Open one animation shot at a time";ok=false;}
  else ok=open_project(paths.firstObject.UTF8String,"Launch Services");
  [application replyToOpenOrPrint:ok?NSApplicationDelegateReplySuccess:NSApplicationDelegateReplyFailure];
}
@end
static std::string choose_path(bool save) {
  if(document_open_test&&!save)return file_open_test_path;
  if (self_test)
    return output_directory + (menu_test_save?"/native-menu.animation.json":"/native-human.animation.json");
  if (save) {
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = @"shot.animation.json";
    return [panel runModal] == NSModalResponseOK ? panel.URL.path.UTF8String : "";
  }
  NSOpenPanel *panel = [NSOpenPanel openPanel];
  return [panel runModal] == NSModalResponseOK ? panel.URL.path.UTF8String : "";
}
static id<MTLTexture> scene_target(){
  if(!scene_texture){auto descriptor=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:scene_width height:scene_height mipmapped:NO];descriptor.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;descriptor.storageMode=MTLStorageModeShared;scene_texture=[metal_device newTextureWithDescriptor:descriptor];}
  return scene_texture;
}
static MTLRenderPassDescriptor *scene_pass(){
  auto pass=[MTLRenderPassDescriptor renderPassDescriptor];pass.colorAttachments[0].texture=scene_target();pass.colorAttachments[0].loadAction=MTLLoadActionClear;pass.colorAttachments[0].storeAction=MTLStoreActionStore;pass.colorAttachments[0].clearColor=MTLClearColorMake(24./255,30./255,38./255,1);return pass;
}
static void start_export() {
  if(exporting||!editor->edit_available())return;
  scene_height=engine.document.rendering.value("outputHeight",720);scene_width=scene_height*16/9;scene_texture=nil;
  if(self_test)export_target=output_directory+(export_only_test?"/hop-study.mov":"/native-human.mov");
  else{
    NSSavePanel *panel=[NSSavePanel savePanel];panel.nameFieldStringValue=@"animation.mov";panel.directoryURL=[NSURL fileURLWithPath:@(output_directory.c_str())];
    if([panel runModal]!=NSModalResponseOK)return;export_target=panel.URL.path.UTF8String;
  }
  export_started=std::chrono::steady_clock::now();
  export_partial=export_target+".partial-"+std::string(NSUUID.UUID.UUIDString.UTF8String)+".mov";
  export_original=engine.document;export_original_playing=engine.playing;
  export_sequence.emplace(engine.document.end,engine.document.fps);export_trace=studio::Json::array();
  exporting=true;export_frame=1;original_frame=engine.document.frame;editor->playing=false;editor->input_locked=true;writer=nil;
}
#include "panel_windows.mm"
#include "workspace_probe.mm"
#include "joint_audit.mm"
@interface StudioController : NSViewController <MTKViewDelegate, NSWindowDelegate>
@property(nonatomic, strong) id<MTLCommandQueue> queue;
@end
@implementation StudioController
- (void)loadView {
  MTKView *view = [[MTKView alloc] initWithFrame:NSMakeRect(0, 0, 1440, 1000) device:metal_device];
  view.framebufferOnly = NO;
  view.preferredFramesPerSecond = 60;
  if(self_test){
    // MTKView stops display-link callbacks when occluded. The regression driver
    // must continue evaluating the identical ImGui/GPU path in the background.
    view.paused=YES;
    [[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"Native editor regression"];
    __weak StudioController *controller=self;
    [NSTimer scheduledTimerWithTimeInterval:1./60 repeats:YES block:^(NSTimer*){[controller drawInMTKView:view];}];
  }
  self.view = view;
  view.delegate = self;
  self.queue = [metal_device newCommandQueue];
  ImGui_ImplOSX_Init(view);
}
- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {
}
- (void)viewWillAppear {
  self.view.window.delegate = self;
}
- (void)windowWillClose:(NSNotification *)n {
  [NSApp terminate:nil];
}
- (void)drawInMTKView:(MTKView *)view {
  @autoreleasepool {
    ImGui::SetCurrentContext(main_context);
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = {float(view.bounds.size.width), float(view.bounds.size.height)};
    float scale = view.window.backingScaleFactor;
    io.DisplayFramebufferScale = {scale, scale};
    id<CAMetalDrawable> drawable = self_test?nil:view.currentDrawable;
    auto descriptor = self_test?[MTLRenderPassDescriptor renderPassDescriptor]:view.currentRenderPassDescriptor;
    static id<MTLTexture> regression_target;
    if(self_test){
      if(std::getenv("STUDIO_TEST_DPI"))scale=std::clamp(float(std::atof(std::getenv("STUDIO_TEST_DPI"))),1.f,2.f);
      int w=int(view.bounds.size.width*scale),h=int(view.bounds.size.height*scale);
      if(!regression_target||regression_target.width!=w||regression_target.height!=h){auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageRenderTarget;regression_target=[metal_device newTextureWithDescriptor:desc];}
      descriptor.colorAttachments[0].texture=regression_target;descriptor.colorAttachments[0].loadAction=MTLLoadActionClear;descriptor.colorAttachments[0].storeAction=MTLStoreActionStore;
    }
    if ((!descriptor || !drawable) && !exporting && !self_test)return;
    if(!descriptor)descriptor=scene_pass();
    ImGui_ImplMetal_NewFrame(descriptor);
    ImGui_ImplOSX_NewFrame(view);
    if (self_test && std::getenv("STUDIO_TEST_DPI")) {
      float test_scale = std::clamp(float(std::atof(std::getenv("STUDIO_TEST_DPI"))), 1.f, 2.f);
      view.autoResizeDrawable = NO;
      view.drawableSize = CGSizeMake(view.bounds.size.width * test_scale, view.bounds.size.height * test_scale);
      io.DisplayFramebufferScale = {test_scale, test_scale};
    }
    // The smoke driver feeds the same ImGui pointer/key input queue used by the native backend.
    static int test_step = std::getenv("STUDIO_RIG_RULES_TEST")?0:std::getenv("STUDIO_LAMP_TEST")?1900:std::getenv("STUDIO_EXPORT_TEST")?2000:(std::getenv("STUDIO_MENU_TEST")?188:0), hold = 0;
    static studio::Json menu_proof=studio::Json::object(),vertex_base,light_base;
    static studio::Json evidence = studio::Json::array();
    static studio::Json baseline, first, second, graph_baseline;
    static studio::Json ring_proof;
    static int crossing_axis = -1;
    static ImGuiKey release_key = ImGuiKey_None;
    if (self_test && release_key != ImGuiKey_None) {
      io.AddKeyEvent(release_key, false);
      release_key = ImGuiKey_None;
    }
    static ImVec2 drag_origin{}, direction{}, key_pointer{}, ring_first{}, ring_second{};
    static int ring_index = 0;
    if (self_test && ++hold > 15) {
      auto rect = [&](const char *name) {
        auto r = editor->widgets.at(name);
        return ImVec2(r[0].get<float>() + r[2].get<float>() * .5f,
                      r[1].get<float>() + r[3].get<float>() * .5f);
      };
      auto mouse = [&](ImVec2 p, bool down) {
        simulated_position = p;
        simulated_down = down;
      };
      if(std::getenv("STUDIO_GLB_TEST")){
        static int step=0;static studio::Json proof=studio::Json::object(),before;static std::string target;
        if(step%2==1)simulated_down=false;
        if(step==0){before=engine.document.save();target=output_directory+"/lamp.glb";setenv("STUDIO_GLB_PATH",target.c_str(),1);mouse(rect("Menu File"),true);}
        if(step==2)mouse(rect("Menu Export Scene"),true);
        if(step==4)mouse(rect("Menu GLB..."),true);
        if(step==6){proof["menuExport"]=std::filesystem::exists(target);proof["unchanged"]=before==engine.document.save();setenv("STUDIO_GLB_PATH","__cancel__",1);mouse(rect("Menu File"),true);}
        if(step==8)mouse(rect("Menu Export Scene"),true);
        if(step==10)mouse(rect("Menu GLB..."),true);
        if(step==12){proof["cancel"]=editor->status=="GLB export canceled"&&before==engine.document.save();setenv("STUDIO_GLB_PATH","/nonexistent-studio-glb-dir/file.glb",1);mouse(rect("Menu File"),true);}
        if(step==14)mouse(rect("Menu Export Scene"),true);
        if(step==16)mouse(rect("Menu GLB..."),true);
        if(step==18){proof["saveError"]=editor->status.find("GLB export failed:")==0&&before==engine.document.save();write_text(output_directory+"/glb-native-proof.json",proof.dump(2));[NSApp terminate:nil];}
        step++;hold=0;
      }else if(std::getenv("STUDIO_MULTICLIP_TEST")){
        static int step=0;static studio::Json proof=studio::Json::object(),before,saved;static int root=0;
        if(step%2==1)simulated_down=false;
        if(step==0){before=engine.document.save();root=engine.document.joints.size();mouse(rect("Menu File"),true);}
        if(step==2)mouse(rect("Menu Import..."),true);
        if(step==4){proof["stagedWithoutMutation"]=before==engine.document.save()&&editor->import_clips.size()==2;capture_path=output_directory+"/selection.png";mouse(rect("Cancel clip import"),true);}
        if(step==6){proof["cancelPreserved"]=before==engine.document.save()&&editor->import_clips.empty();mouse(rect("Menu File"),true);}
        if(step==8)mouse(rect("Menu Import..."),true);
        if(step==10)mouse(rect("Import clip 1"),true);
        if(step==12)mouse(rect("Import selected clip"),true);
        if(step==14){proof["selectedTurn"]=engine.document.imports.size()==1&&engine.document.imports[0]["sourceClip"]=="Turn"&&engine.document.imports[0]["animationEnd"]==49;auto after=engine.document.save();bool same=true;for(size_t j=0;j<before["joints"].size();j++)same&=before["joints"][j]==after["joints"][j];proof["existingKeys"]=same;proof["timingCamera"]=before["end"]==after["end"]&&before["fps"]==after["fps"]&&before["cameras"]==after["cameras"];editor->command({{"op","seek"},{"frame",49}});editor->command({{"op","value"},{"joint",root+3},{"channel",0},{"frame",49},{"value",.25}});saved=engine.document.save();write_text(output_directory+"/native-human.animation.json",saved.dump(2));editor->open_file();proof["editedEmbeddedReopen"]=engine.document.save()==saved;setenv("STUDIO_GLB_PATH",(output_directory+"/turn-edited.glb").c_str(),1);mouse(rect("Menu File"),true);}
        if(step==16)mouse(rect("Menu Export Scene"),true);
        if(step==18)mouse(rect("Menu GLB..."),true);
        if(step==20){proof["menuExport"]=std::filesystem::exists(output_directory+"/turn-edited.glb");editor->command({{"op","poseValue"},{"joint",root+3},{"channel",1},{"value",.3}});saved=engine.document.save();editor->import_model_file();proof["draftProtected"]=saved==engine.document.save()&&engine.document.draft.size()==1&&editor->import_clips.empty();capture_path=output_directory+"/draft-protected.png";write_text(output_directory+"/proof.json",proof.dump(2));}
        if(step==22)[NSApp terminate:nil];step++;hold=0;
      }else if(std::getenv("STUDIO_RIG_IMPORT_TEST")){
        static int step=0;static studio::Json proof=studio::Json::object(),before,saved;static size_t count=0;static int root=0;
        if(step%2==1)simulated_down=false;
        if(step==0){before=engine.document.save();count=editor->asset.owners.size();root=engine.document.joints.size();capture_path=output_directory+"/rig-before.png";mouse(rect("Menu File"),true);}
        if(step==2)mouse(rect("Menu Import..."),true);
        if(step==4){proof["embeddedSkin"]=engine.document.imports.size()==1&&editor->asset.owners.size()==count+3&&engine.document.joints.size()==size_t(root+5);proof["rootSelected"]=engine.selected==root;bool keys=true;auto after=engine.document.save();for(size_t j=0;j<before["joints"].size();j++)keys&=before["joints"][j]==after["joints"][j];proof["existingKeys"]=keys;proof["timingCamera"]=before["end"]==after["end"]&&before["fps"]==after["fps"]&&before["frame"]==after["frame"]&&before["cameras"]==after["cameras"];editor->command({{"op","seek"},{"frame",25}});proof["sourceAnimation"]=std::abs(editor->asset.positions[(count+2)*3+1]-2)<1e-5;mouse(rect("Menu Animation"),true);}
        if(step==6)mouse(rect("Menu Shot Review"),true);
        if(step==8)mouse(rect("Mark current frame"),true);
        if(step==10)mouse(rect("Pose ghosts"),true);
        if(step==12){proof["marker"]=engine.document.review_markers.size()==1;proof["ghostToggle"]=editor->pose_ghosts;editor->command({{"op","value"},{"joint",root+3},{"channel",0},{"frame",25},{"value",.25}});proof["editedSkin"]=std::abs(editor->asset.positions[(count+2)*3]-2.25f)<1e-5;saved=engine.document.save();write_text(output_directory+"/native-human.animation.json",saved.dump(2));std::string source=std::getenv("STUDIO_IMPORT_FILE");std::filesystem::rename(source,source+".relocated");editor->open_file();proof["embeddedReopen"]=engine.document.save()==saved;std::filesystem::rename(source+".relocated",source);capture_path=output_directory+"/rig-review.png";setenv("STUDIO_GLB_PATH",(output_directory+"/native-rig.glb").c_str(),1);mouse(rect("Menu File"),true);}
        if(step==14)mouse(rect("Menu Export Scene"),true);
        if(step==16)mouse(rect("Menu GLB..."),true);
        if(step==18){proof["menuReexport"]=std::filesystem::exists(output_directory+"/native-rig.glb");proof["exportUnchanged"]=engine.document.save()==saved;write_text(output_directory+"/rig-native-proof.json",proof.dump(2));}
        if(step==20)[NSApp terminate:nil];step++;hold=0;
      }else if(std::getenv("STUDIO_IMPORT_TEST")){
        static int step=0;static studio::Json proof=studio::Json::object(),before,imported,moved;
        static size_t vertices=0;static int imported_joint_index=0;static ImVec2 start{},axis{};
        if(step%2==1)simulated_down=false;
        if(step==0)before=engine.document.save();
        if(step==0){vertices=editor->asset.owners.size();proof["originalRange"]=engine.playback_range;capture_path=output_directory+"/before-import.png";mouse(rect("Menu File"),true);}
        if(step==2)mouse(rect("Menu Import Options..."),true);
        if(step==4)mouse(rect("Choose GLB"),true);
        if(step==6){
          imported=engine.document.save();imported_joint_index=int(engine.document.joints.size())-1;
          proof["embeddedGeometry"]=engine.document.imports.size()==1&&editor->asset.owners.size()==vertices+36;
          bool keys=true;for(size_t j=0;j<before["joints"].size();j++)keys&=before["joints"][j]==imported["joints"][j];proof["keysPreserved"]=keys;
          proof["timingCameraPreserved"]=before["end"]==imported["end"]&&before["fps"]==imported["fps"]&&before["frame"]==imported["frame"]&&before["cameras"]==imported["cameras"]&&proof["originalRange"]==studio::Json(engine.playback_range);
          editor->import_options_open=false;mouse(rect(engine.document.joints.back().name.c_str()),true);
        }
        if(step==8){proof["outlinerSelected"]=engine.selected==imported_joint_index;mouse(rect("Move"),true);}
        if(step==10){moved=editor->asset.probes();auto base=editor->points[imported_joint_index],tip=editor->axes[imported_joint_index][0];start={base.x+(tip.x-base.x)*.7f,base.y+(tip.y-base.y)*.7f};float length=std::hypot(tip.x-base.x,tip.y-base.y);axis={(tip.x-base.x)/length,(tip.y-base.y)/length};mouse(start,true);}
        if(step==11)mouse({start.x+axis.x*40,start.y+axis.y*40},true);
        if(step==12)mouse({start.x+axis.x*70,start.y+axis.y*70},true);
        if(step==14){proof["viewportTransform"]=moved!=editor->asset.probes();editor->command({{"op","selectedKeys"},{"channels",studio::Json::array({{{"joint",imported_joint_index},{"channel",0}}})}});auto saved=engine.document.save();write_text(output_directory+"/imported.animation.json",saved.dump(2));write_text(output_directory+"/native-human.animation.json",saved.dump(2));std::string source=std::getenv("STUDIO_IMPORT_FILE"),moved_source=source+".relocated";std::filesystem::rename(source,moved_source);editor->open_file();proof["sourceRelocation"]=!std::filesystem::exists(source);proof["embeddedReopen"]=engine.document.save()==saved;std::filesystem::rename(moved_source,source);capture_path=output_directory+"/after-import.png";mouse(rect("Menu File"),true);}
        if(step==16)mouse(rect("Menu Import..."),true);
        if(step==18){proof["nameCollision"]=engine.document.imports.size()==2&&engine.document.imports[1]["name"]=="import-cube_2";auto saved=engine.document.save();editor->command({{"op","undo"}});proof["undo"]=engine.document.imports.size()==1;editor->command({{"op","redo"}});proof["redo"]=engine.document.save()==saved;
          std::string original=std::getenv("STUDIO_IMPORT_FILE");for(auto name:{"broken.glb","unsupported-skin.glb"}){auto file=(std::filesystem::path(original).parent_path()/name).string();setenv("STUDIO_IMPORT_FILE",file.c_str(),1);editor->import_model_file();proof[name]=engine.document.save()==saved&&editor->status.find("Imported ")!=0;}setenv("STUDIO_IMPORT_FILE","__cancel__",1);editor->import_model_file();proof["cancelPreserved"]=engine.document.save()==saved;setenv("STUDIO_IMPORT_FILE",original.c_str(),1);
        }
        if(step==20){engine.document.end=2;engine.document.rendering["engine"]="Preview";engine.document.rendering["outputHeight"]=720;start_export();}
        if(step==22){if(exporting){hold=0;}else{proof["exportCompleted"]=studio::Json::parse(read_text(output_directory+"/native-video-status.json")).value("completed",false);write_text(output_directory+"/import-native-proof.json",proof.dump(2));step++;}}
        else step++;
        if(step==24)[NSApp terminate:nil];hold=0;
      }else if(std::getenv("STUDIO_EDITOR_UI_TEST")){
        static int step=0;static studio::Json proof=studio::Json::object(),saved;
        if(step%2==1)simulated_down=false;
        if(step==0){editor->command({{"op","seek"},{"frame",148}});mouse(rect("LowerArm_JNT"),true);}
        if(step==2){proof["jointSelected"]=engine.selected==2;saved=engine.document.save();capture_path=output_directory+"/ui-lamp.png";mouse(rect("Rotate Z"),true);}
        if(step==4){io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddKeyEvent(ImGuiKey_A,true);}
        if(step==5){io.AddKeyEvent(ImGuiKey_A,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);}
        if(step==6)io.AddInputCharactersUTF8("35");
        if(step==7){io.AddKeyEvent(ImGuiKey_Enter,true);release_key=ImGuiKey_Enter;}
        if(step==8){proof["numericPoseEdited"]=std::abs(engine.document.posed(2,5)-35)<.001f;mouse(rect("Record pose key"),true);}
        if(step==10){proof["keyRecorded"]=!engine.document.draft.size()&&engine.document.save()!=saved;capture_path=output_directory+"/ui-key-edit.png";mouse(rect("Undo"),true);}
        if(step==12){proof["keyUndo"]=engine.document.save()==saved;mouse(rect("Play"),true);}
        if(step==14){simulated_down=false;}
        if(step==16){proof["playAdvanced"]=editor->playing&&engine.document.frame>150;capture_path=output_directory+"/ui-playing.png";io.AddKeyEvent(ImGuiKey_Space,true);release_key=ImGuiKey_Space;}
        if(step==18){proof["spacePaused"]=!editor->playing;write_text(output_directory+"/editor-ui-proof.json",proof.dump(2));}
        if(step==20)[NSApp terminate:nil];
        step++;hold=0;
      }else if(std::getenv("STUDIO_FILE_EXAMPLES_TEST")){
        static int step=0;static studio::Json proof=studio::Json::object(),wave_state;
        if(step%2==1)simulated_down=false;
        if(step==0){proof["toolbarButtonsRemoved"]=!editor->widgets.contains("New shot")&&!editor->widgets.contains("Wave example");editor->model_choice=2;mouse(rect("Menu File"),true);}
        if(step==2)mouse(rect("Menu New shot"),true);
        if(step==4){proof["fileNewUsesSelectedModel"]=engine.document.model=="lamp-stage-rigged"&&engine.document.name=="Untitled shot"&&engine.document.joints[1].channels[0].keys.empty();mouse(rect("Menu Examples"),true);}
        if(step==6)mouse(rect("Menu Wave example"),true);
        if(step==8){proof["examplesWave"]=engine.document.model=="portfolio-human-rigged"&&engine.document.name=="Human wave"&&!engine.document.joints[0].channels[0].keys.empty();wave_state=engine.document.save();editor->command({{"op","beginEdit"}});mouse(rect("Menu File"),true);}
        if(step==10)mouse(rect("Menu New shot"),true);
        if(step==12){proof["newDisabledDuringEdit"]=engine.document.save()==wave_state&&bool(engine.drag_base);mouse(rect("Menu Examples"),true);}
        if(step==14)mouse(rect("Menu Wave example"),true);
        if(step==16){proof["waveDisabledDuringEdit"]=engine.document.save()==wave_state&&bool(engine.drag_base);editor->command({{"op","cancelDrag"}});io.AddKeyEvent(ImGuiKey_Escape,true);release_key=ImGuiKey_Escape;capture_path=output_directory+"/file-examples-native.png";write_text(output_directory+"/file-examples-proof.json",proof.dump(2));}
        if(step==18)[NSApp terminate:nil];
        step++;hold=0;
      }else if(document_open_test){
        static int stage=0;static studio::Json proof=studio::Json::object(),samples=studio::Json::array();
        if(stage==0&& !opened_project.empty()){
          file_open_test_path=opened_project;proof["coldOpen"]=open_events;proof["pid"]=int(getpid());
          editor->command({{"op","seek"},{"frame",110}});mouse(rect("Play"),true);stage=1;
        }else if(stage==1){simulated_down=false;stage=2;}
        else if(stage==2){
          auto state=editor->state();samples.push_back(state);
          capture_path=output_directory+"/play-"+std::to_string(int(engine.document.frame))+".png";
          if(engine.document.frame>=185){proof["playButtonAdvanced"]=editor->playing;io.AddKeyEvent(ImGuiKey_Space,true);release_key=ImGuiKey_Space;stage=3;}
        }else if(stage==3){proof["spacePaused"]=!editor->playing;proof["samples"]=samples;editor->command({{"op","seek"},{"frame",engine.document.end}});io.AddKeyEvent(ImGuiKey_Space,true);release_key=ImGuiKey_Space;stage=4;}
        else if(stage==4){proof["lastFrameLooped"]=editor->playing&&engine.document.frame<engine.document.end;proof["afterLastFrame"]=editor->state();io.AddKeyEvent(ImGuiKey_Space,true);release_key=ImGuiKey_Space;stage=5;}
        else if(stage==5){proof["pausedAgain"]=!editor->playing;mouse(rect("Menu File"),true);stage=6;}
        else if(stage==6){simulated_down=false;stage=7;}
        else if(stage==7){mouse(rect("Menu Open project..."),true);stage=8;}
        else if(stage==8){simulated_down=false;stage=9;}
        else if(stage==9){
          proof["fileMenuOpened"]=open_events.back()["source"]=="File Open"&&open_events.back()["accepted"]==true;
          editor->command({{"op","poseValue"},{"joint",0},{"channel",0},{"value",.25}});
          auto draft=engine.document.draft;auto before=engine.document.save();
          proof["draftOpenRejected"]=!open_project(file_open_test_path,"Draft protection regression");
          proof["draftPreserved"]=engine.document.draft==draft&&engine.document.save()==before;
          editor->command({{"op","seek"},{"frame",1}});
          proof["finalState"]=editor->state();write_text(output_directory+"/document-playback-proof.json",proof.dump(2));stage=10;
        }
        hold=0;
      }else if(std::getenv("STUDIO_RIG_RULES_TEST")){
        if(test_step%2==1)simulated_down=false;
        if(test_step==0){editor->new_shot("lamp-stage-rigged");engine.selected=2;editor->controls_open=true;}
        if(test_step==2)mouse(rect("Local channel rules"),true);
        if(test_step==4)mouse(rect("Rule lock 0"),true);
        if(test_step==6){menu_proof["lockPointer"]=engine.document.joints[2].localRules[0].locked;mouse(rect("Rule min enabled 3"),true);}
        if(test_step==8){menu_proof["minPointer"]=engine.document.joints[2].localRules[3].minEnabled;mouse(rect("Rule max enabled 3"),true);}
        if(test_step==10){auto &d=engine.document;menu_proof["maxPointer"]=d.joints[2].localRules[3].maxEnabled;auto saved=d.save();editor->command({{"op","undo"}});menu_proof["undo"]=!d.joints[2].localRules[3].maxEnabled;editor->command({{"op","redo"}});menu_proof["redo"]=d.save()==saved;editor->load_project(saved);menu_proof["reopen"]=d.save()==saved;write_text(output_directory+"/native-local-rules-proof.json",menu_proof.dump(2));write_text(output_directory+"/native-local-rules.animation.json",saved.dump(2));capture_path=output_directory+"/native-local-rules.png";}
        if(test_step==12)[NSApp terminate:nil];
        test_step++;hold=0;
      }else if(std::getenv("STUDIO_LAMP_TEST")&&test_step<2000){
        int phase=test_step-1900;
        if(phase%2==1)simulated_down=false;
        if(phase==0)mouse(rect("Menu Create"),true);
        if(phase==2)mouse(rect("Menu Lamp stage shot"),true);
        if(phase==4){baseline=editor->state();mouse(rect("Camera X"),true);drag_origin=rect("Camera X");}
        if(phase==5)mouse({drag_origin.x+15,drag_origin.y},true);
        if(phase==6){first=editor->state();mouse({drag_origin.x+40,drag_origin.y},true);}
        if(phase==7){second=editor->state();simulated_down=false;}
        if(phase==8){auto now=editor->state();menu_proof["cameraLive"]=first["evaluatedCamera"]!=baseline["evaluatedCamera"]&&second["evaluatedCamera"]!=first["evaluatedCamera"];menu_proof["cameraOneUndo"]=now["undo"].get<int>()==baseline["undo"].get<int>()+1;menu_proof["cameraRelease"]=now["evaluatedCamera"]==second["evaluatedCamera"];mouse(rect("Menu Edit"),true);}
        if(phase==10)mouse(rect("Menu Undo"),true);
        if(phase==12){menu_proof["cameraUndo"]=editor->state()["cameras"]==baseline["cameras"];mouse(rect("Menu Panels"),true);}
        if(phase==14)mouse(rect("Menu Perspective editor"),true);
        if(phase==16){menu_proof["separateEditorCamera"]=editor->view_camera==-1&&engine.document.render_camera==0;mouse(rect("Menu Panels"),true);}
        if(phase==18)mouse(rect("Menu Look Through Selected"),true);
        if(phase==20){menu_proof["lookThroughSelected"]=editor->view_camera==0;auto snap=editor->state();menu_proof["gateOutputMatrix"]=snap["viewportProjection"]["matrix"]==snap["framing"]["matrix"];write_text(output_directory+"/lamp-camera-ui-state.json",snap.dump(2));capture_path=output_directory+"/lamp-camera-gate.png";editor->command({{"op","seek"},{"frame",142}});}
        if(phase==22){capture_path=output_directory+"/lamp-apex-editor.png";editor->command({{"op","seek"},{"frame",166}});}
        if(phase==24){capture_path=output_directory+"/lamp-landing-editor.png";editor->command({{"op","seek"},{"frame",1}});mouse(rect("Menu File"),true);}
        if(phase==26)mouse(rect("Menu Save project"),true);
        if(phase==28){
          auto saved=studio::Json::parse(read_text(output_directory+"/native-human.animation.json"));write_text(output_directory+"/lamp-stage.animation.json",saved.dump(2));
          editor->load_project(saved);menu_proof["roundtrip"]=engine.document.save()==saved;
          editor->selected_camera=editor->view_camera=0;editor->camera_open=false;
          write_text(output_directory+"/lamp-native-ui-proof.json",menu_proof.dump(2));
          test_step=1999;
        }
        test_step++;hold=0;
      }else if(export_only_test){
        int phase=test_step-2000;
        if(phase==0)mouse(rect("Menu Modeling"),true);
        if(phase%2==1)simulated_down=false;
        if(phase==2)mouse(rect("Menu Modeling Toolkit"),true);
        if(phase==4)mouse(rect("Menu Rendering"),true);
        if(phase==6)mouse(rect("Menu Render Settings"),true);
        if(std::getenv("STUDIO_RAY_TEST")){
          if(phase==8)mouse(rect("Render engine RayTracing"),true);
          if(phase==10)mouse(rect("1080p output"),true);
          if(std::getenv("STUDIO_GPU_TEST")){
            if(phase==12)mouse(rect("Ray backend GPU"),true);
            if(phase>=14)phase-=6;else if(phase>=8)phase=-1;
          }else {if(phase>=12)phase-=4;else if(phase>=8)phase=-1;}
        }
        if(phase==8){capture_path=output_directory+"/editor-overlays-before-export.png";mouse(rect("Menu File"),true);}
        if(phase==10)mouse(rect("Menu Export video..."),true);
        if(phase==12)write_text(output_directory+"/native-export-ui-proof.json",studio::Json{{"fileMenuExport",exporting},{"rigVisible",editor->show_rig},{"modelingPanelVisible",editor->modeling_open},{"renderPanelVisible",editor->render_open},{"tool",editor->tool},{"camera",engine.document.camera},{"size",{scene_width,scene_height}}}.dump(2));
        test_step++;hold=0;
      } else if (test_step == 0) {
        mouse(rect("Wave example"), true);
        test_step++;
        hold = 0;
      } else if (test_step == 1) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step >= 2 && test_step < 110) {
        int local = (test_step - 2) % 12, axis = ((test_step - 2) / 12) % 3, mode = (test_step - 2) / 36;
        auto state = editor->state();
        if (local == 0)
          mouse(rect(mode == 0 ? "Move" : mode == 1 ? "Rotate" : "Scale"), true);
        if (local == 1)
          simulated_down = false;
        if (local == 2) mouse(rect(mode == 1 ? "RightWrist_JNT" : "RightShoulder_JNT"), true);
        if (local == 3) simulated_down = false;
        if (local == 4) {
          baseline = state;
          int j = engine.selected;
          drag_origin = editor->axes[j][axis];
          if (mode == 1) {
            float best = -1;
            for (int i = 0; i < 128; i++) {
              auto p = editor->rings[axis][i];
              float nearest = 10000;
              for (int a = 0; a < 3; a++) if (a != axis)
                for (auto q : editor->rings[a]) nearest = std::min(nearest,std::hypot(p.x-q.x,p.y-q.y));
              if (nearest > best) { best = nearest; ring_index = i; }
            }
            drag_origin = editor->rings[axis][ring_index];
            ring_first = editor->rings[axis][(ring_index+8)%128];
            ring_second = editor->rings[axis][(ring_index+16)%128];
          }
          direction = {drag_origin.x - editor->points[j].x, drag_origin.y - editor->points[j].y};
          float len = std::hypot(direction.x, direction.y);
          direction = {direction.x / len, direction.y / len};
          mouse(drag_origin, true);
        }
        if (local == 5) {
          simulated_position = mode == 1 ? ring_first : ImVec2{drag_origin.x + direction.x * 18, drag_origin.y + direction.y * 18};
          capture_path = output_directory + "/native-drag-" + std::to_string(mode) + "-" + std::to_string(axis) + "-first.png";
        }
        if (local == 6) {
          first = state;
          capture_path = output_directory + "/native-drag-" + std::to_string(mode) + "-" + std::to_string(axis) + "-second.png";
          simulated_position = mode == 1 ? ring_second : ImVec2{drag_origin.x + direction.x * 38, drag_origin.y + direction.y * 38};
        }
        if (local == 7) {
          second = state;
          simulated_down = false;
        }
        if (local == 8) {
          bool moved = first["meshProbe"] != baseline["meshProbe"] &&
                       second["meshProbe"] != first["meshProbe"];
          bool continuous = state["meshProbe"] == second["meshProbe"];
          evidence.push_back({{"axis", axis}, {"mode", mode == 0 ? "Move" : mode == 1 ? "Rotate" : "Scale"},
                              {"selectedJoint", baseline["selected"]},
                              {"capturedAxis", second["dragAxis"]},
                              {"framebufferScale", second["framebufferScale"]},
                              {"ringRadiusPixels", second["ringRadiusPixels"]},
                              {"parentUnchanged", first["meshProbe"][0]["position"] ==
                                                      baseline["meshProbe"][0]["position"]},
                              {"beforeMouseUpMeshChanged", moved},
                              {"axesChanged", first["rig"] != second["rig"]},
                              {"releaseContinuous", continuous},
                              {"parentWorld", baseline["world"][1]},
                              {"beforeVertices", baseline["meshProbe"]},
                              {"firstVertices", first["meshProbe"]},
                              {"secondVertices", second["meshProbe"]}});
          mouse(rect("Undo"), true);
        }
        if (local == 9)
          simulated_down = false;
        if (local == 10) {
          bool undo = state["meshProbe"] == baseline["meshProbe"];
          evidence.back()["oneUndoRestores"] = undo;
          mouse(rect("Redo"), true);
        }
        if (local == 11)
          simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 110) {
        editor->tool = 0;
        drag_origin = editor->axes[engine.selected][0];
        direction = {drag_origin.x-editor->points[engine.selected].x,drag_origin.y-editor->points[engine.selected].y};
        float len = std::hypot(direction.x,direction.y);
        direction = {direction.x/len,direction.y/len};
        baseline = editor->state();
        mouse(drag_origin,true);
        test_step++;hold=0;
      } else if (test_step == 111) {
        simulated_position = {drag_origin.x+direction.x*18,drag_origin.y+direction.y*18};
        test_step++;hold=0;
      } else if (test_step == 112) {
        first = editor->state();
        simulated_position = {-FLT_MAX,-FLT_MAX};
        simulated_down = false;
        simulated_focus = false;
        test_step++;hold=0;
      } else if (test_step == 113) {
        auto state = editor->state();
        evidence.back()["focusLossPreservesPose"] = first["meshProbe"] != baseline["meshProbe"] && state["meshProbe"] == first["meshProbe"] && !editor->dragging;
        simulated_focus = true;
        test_step++;hold=0;
      } else if (test_step == 114) {
        mouse(rect("Record pose key"), true);
        test_step++;
        hold = 0;
      } else if (test_step == 115) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 116) {
        mouse(rect("Save project"), true);
        test_step++;
        hold = 0;
      } else if (test_step == 117) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 118) {
        mouse(rect("Play"), true);
        test_step++;
        hold = 0;
      } else if (test_step == 119) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 120) {
        auto state = editor->state();
        evidence.push_back({{"playbackAdvanced", state["frame"].get<float>() != 24},
                            {"metalDevice", std::string(metal_device.name.UTF8String)},
                            {"nativeBinary", true},
                            {"sharedCppImGui", true}});
        write_text(output_directory + "/native-ui-verification.json", evidence.dump(2));
        editor->playing = false;
        capture_path = output_directory + "/native-imgui.png";
        test_step++;
        hold = 0;
      } else if (test_step == 121) {
        mouse(editor->points[4], true);
        test_step++;
        hold = 0;
      } else if (test_step == 122) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 123) {
        evidence.back()["pointHitOtherJoint"] = engine.selected == 4;
        mouse(editor->points[6], true);
        test_step++;
        hold = 0;
      } else if (test_step == 124) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 125) {
        evidence.back()["pointHitShoulder"] = engine.selected == 6;
        mouse(rect("Graph editor"), true);
        test_step++;
        hold = 0;
      } else if (test_step == 126) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 127) {
        graph_baseline = editor->state()["joints"][6]["channels"][5];
        key_pointer = rect("Key 24");
        mouse(key_pointer, true);
        test_step++;
        hold = 0;
      } else if (test_step == 128) {
        simulated_position = {key_pointer.x + 55, key_pointer.y - 12};
        test_step++;
        hold = 0;
      } else if (test_step == 129) {
        evidence.back()["graphPointerEditsKey"] =
            editor->state()["joints"][6]["channels"][5] != graph_baseline;
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 130) {
        mouse(rect("Undo"), true);
        test_step++;
        hold = 0;
      } else if (test_step == 131) {
        simulated_down = false;
        test_step++;
        hold = 0;
      } else if (test_step == 132) {
        evidence.back()["graphOneUndoRestores"] =
            editor->state()["joints"][6]["channels"][5] == graph_baseline;
        write_text(output_directory + "/native-ui-verification.json", evidence.dump(2));
        editor->load_project(studio::Json::parse(read_text(project_path)));
        engine.selected = 6;
        editor->graph = true;
        write_text(output_directory + "/native-comparison-state.json", editor->state().dump(2));
        editor->tool = 0;
        capture_path = output_directory + "/native-mode-move.png";
        test_step++;
        hold = 0;
      } else if (test_step == 133) {
        editor->tool = 1;
        capture_path = output_directory + "/native-mode-rotate.png";
        test_step++;
        hold = 0;
      } else if (test_step == 134) {
        editor->tool = 1;
        engine.selected = 8;
        editor->handle_scale = 1;
        simulated_position = {400,400};
        test_step++;hold=0;
      } else if (test_step == 135) {
        float nearest = 10000;
        ImVec2 crossing{};
        for (auto p : editor->rings[0]) for (auto q : editor->rings[1]) {
          float distance = std::hypot(p.x-q.x,p.y-q.y);
          if (distance < nearest) { nearest=distance;crossing={(p.x+q.x)*.5f,(p.y+q.y)*.5f}; }
        }
        mouse(crossing,false);
        test_step++;hold=0;
      } else if (test_step == 136) {
        baseline = editor->state();
        crossing_axis = editor->hover_axis;
        simulated_down = true;
        test_step++;hold=0;
      } else if (test_step == 137) {
        ring_proof["hoverMatchesCapture"] = crossing_axis >= 0 && editor->dragging && editor->drag_axis == crossing_axis;
        simulated_position = editor->rings[(crossing_axis+1)%3][32];
        test_step++;hold=0;
      } else if (test_step == 138) {
        ring_proof["axisLocked"] = editor->dragging && editor->drag_axis == crossing_axis;
        io.AddKeyEvent(ImGuiKey_Escape,true);release_key=ImGuiKey_Escape;
        test_step++;hold=0;
      } else if (test_step == 139) {
        simulated_down = false;
        ring_proof["escapeRestores"] = !editor->dragging && editor->state()["meshProbe"] == baseline["meshProbe"];
        simulated_position = editor->rings[0][16];
        io.AddKeyEvent(ImGuiKey_Minus,true);release_key=ImGuiKey_Minus;
        test_step++;hold=0;
      } else if (test_step == 140) {
        ring_proof["minusShrinks"] = std::abs(editor->handle_scale-.9f)<.001f;
        io.AddKeyEvent(ImGuiKey_Equal,true);release_key=ImGuiKey_Equal;
        test_step++;hold=0;
      } else if (test_step == 141) {
        ring_proof["plusRestores"] = std::abs(editor->handle_scale-1.f)<.001f;
        io.AddKeyEvent(ImGuiMod_Ctrl,true);
        io.AddKeyEvent(ImGuiKey_Minus,true);release_key=ImGuiKey_Minus;
        test_step++;hold=0;
      } else if (test_step == 142) {
        ring_proof["modifierGuard"] = std::abs(editor->handle_scale-1.f)<.001f;
        io.AddKeyEvent(ImGuiMod_Ctrl,false);
        ring_proof["framebufferScale"] = editor->state()["framebufferScale"];
        ring_proof["ringRadiusPixels"] = editor->ring_radius_pixels;
        write_text(output_directory+"/native-ring-proof.json",ring_proof.dump(2));
        simulated_position = {400,400};
        capture_path = output_directory+"/native-wrist-rings.png";
        test_step++;hold=0;
      } else if (test_step == 143) {
        editor->wave();engine.selected=6;editor->channel=5;editor->graph=false;
        editor->command({{"op","seek"},{"frame",12}});
        test_step++;hold=0;
      } else if (test_step == 144) {
        baseline=editor->state();auto r=editor->widgets.at("Tweener");
        drag_origin={r[0].get<float>()+8+174*.25f,r[1].get<float>()+r[3].get<float>()*.5f};
        mouse(drag_origin,true);test_step++;hold=0;
      } else if (test_step == 145) {
        first=editor->state();write_text(output_directory+"/native-tweener-25-state.json",first.dump(2));
        capture_path=output_directory+"/native-tweener-25.png";
        simulated_position.x+=174*.5f;test_step++;hold=0;
      } else if (test_step == 146) {
        second=editor->state();write_text(output_directory+"/native-tweener-75-state.json",second.dump(2));
        capture_path=output_directory+"/native-tweener-75.png";simulated_down=false;test_step++;hold=0;
      } else if (test_step == 147) {
        auto released=editor->state();studio::Json proof;
        proof["live25"]=first["tweenActive"]==true && first["meshProbe"]!=baseline["meshProbe"];
        proof["live75"]=second["tweenActive"]==true && second["meshProbe"]!=first["meshProbe"];
        proof["fixedFrame"]=first["frame"]==12 && second["frame"]==12;
        proof["continuousRelease"]=released["meshProbe"]==second["meshProbe"] && released["tweenActive"]==false;
        proof["oneUndo"]=released["undo"].get<int>()==baseline["undo"].get<int>()+1;
        auto project=engine.document.save();editor->command({{"op","undo"}});
        proof["undoRestores"]=editor->state()["joints"]==baseline["joints"] && editor->state()["meshProbe"]==baseline["meshProbe"];
        editor->load_project(project);proof["reopen"]=editor->state()["meshProbe"]==released["meshProbe"];
        write_text(output_directory+"/native-tweener.animation.json",project.dump(2));
        write_text(output_directory+"/native-tweener-proof.json",proof.dump(2));
        auto r=editor->widgets.at("Tweener");mouse({r[0].get<float>()+25,r[1].get<float>()+r[3].get<float>()*.5f},true);baseline=editor->state();
        test_step++;hold=0;
      } else if (test_step == 148) {
        io.AddKeyEvent(ImGuiKey_Escape,true);release_key=ImGuiKey_Escape;test_step++;hold=0;
      } else if (test_step == 149) {
        auto proof=studio::Json::parse(read_text(output_directory+"/native-tweener-proof.json"));
        proof["escapeRestores"]=editor->state()["meshProbe"]==baseline["meshProbe"] && !engine.tween;
        write_text(output_directory+"/native-tweener-proof.json",proof.dump(2));simulated_down=false;test_step++;hold=0;
      } else if (test_step == 150) {
        editor->wave();engine.selected=8;editor->controls_open=true;simulated_down=false;test_step++;hold=0;
      } else if (test_step == 151) {
        mouse(rect("Create two-bone IK"),true);test_step++;hold=0;
      } else if (test_step == 152) {
        simulated_down=false;test_step++;hold=0;
      } else if (test_step == 153) {
        baseline=editor->state();auto target=engine.document.ik.at(0).at("target").get<std::array<float,3>>();target[0]+=.1f;
        editor->command({{"op","ikSet"},{"index",0},{"target",target}});capture_path=output_directory+"/native-character-ik.png";test_step++;hold=0;
      } else if (test_step == 154) {
        first=editor->state();mouse(rect("IK enabled 0"),true);test_step++;hold=0;
      } else if (test_step == 155) {
        simulated_down=false;test_step++;hold=0;
      } else if (test_step == 156) {
        studio::Json proof;proof["createIKButton"]=first["ik"].size()==1;proof["targetSkinChanged"]=first["meshProbe"]!=baseline["meshProbe"];
        proof["FKButton"]=engine.document.ik[0]["enabled"]==false && editor->state()["meshProbe"]!=first["meshProbe"];
        write_text(output_directory+"/native-character-proof.json",proof.dump(2));baseline=editor->state();mouse(rect("New additive layer"),true);test_step++;hold=0;
      } else if (test_step == 157) {
        simulated_down=false;test_step++;hold=0;
      } else if (test_step == 158) {
        editor->command({{"op","value"},{"joint",8},{"channel",5},{"value",25}});auto r=editor->widgets.at("Layer weight 0");mouse({r[0].get<float>()+130,r[1].get<float>()+r[3].get<float>()*.5f},true);test_step++;hold=0;
      } else if (test_step == 159) {
        first=editor->state();simulated_down=false;capture_path=output_directory+"/native-character-layer.png";test_step++;hold=0;
      } else if (test_step == 160) {
        mouse(rect("Layer mute 0"),true);test_step++;hold=0;
      } else if (test_step == 161) {
        simulated_down=false;test_step++;hold=0;
      } else if (test_step == 162) {
        auto proof=studio::Json::parse(read_text(output_directory+"/native-character-proof.json"));
        proof["createLayerButton"]=engine.document.layers.size()==1;proof["weightSlider"]=std::abs(first["layers"][0]["weight"].get<float>()-.5f)<.03f && first["meshProbe"]!=baseline["meshProbe"];
        proof["muteButton"]=engine.document.layers[0]["mute"]==true && editor->state()["meshProbe"]==baseline["meshProbe"];
        write_text(output_directory+"/native-character-proof.json",proof.dump(2));mouse(rect("Constrain selected"),true);test_step++;hold=0;
      } else if (test_step == 163) {
        simulated_down=false;test_step++;hold=0;
      } else if (test_step == 164) {
        auto proof=studio::Json::parse(read_text(output_directory+"/native-character-proof.json"));proof["createConstraintButton"]=engine.document.constraints.size()==1;
        auto saved=engine.document.save();auto before=editor->state();editor->load_project(saved);proof["characterReopen"]=editor->state()["world"]==before["world"] && editor->state()["meshProbe"]==before["meshProbe"];
        write_text(output_directory+"/native-character-proof.json",proof.dump(2));write_text(output_directory+"/native-character.animation.json",saved.dump(2));capture_path=output_directory+"/native-character-constraints.png";editor->controls_open=false;test_step++;hold=0;
      } else if (test_step == 165) {
        editor->wave();editor->command({{"op","seek"},{"frame",12}});
        editor->controls_open=false;editor->selected_channels.fill(false);simulated_down=false;test_step=1000;hold=0;
      } else if(test_step==1000){
        mouse(rect("Select Translate X"),true);test_step=166;hold=0;
      } else if(test_step==166){
        simulated_down=false;io.AddKeyEvent(ImGuiMod_Super,true);test_step++;hold=0;
      } else if(test_step==167){
        mouse(rect("Select Rotate Z"),true);test_step++;hold=0;
      } else if(test_step==168){
        simulated_down=false;
        editor->command({{"op","poseValue"},{"joint",6},{"channel",0},{"value",.42}});
        editor->command({{"op","poseValue"},{"joint",6},{"channel",1},{"value",.23}});
        baseline=editor->state();test_step++;hold=0;
      } else if(test_step==169){
        io.AddKeyEvent(ImGuiMod_Super,false);mouse(rect("Key selected channels"),true);test_step++;hold=0;
      } else if(test_step==170){
        simulated_down=false;test_step++;hold=0;
      } else if(test_step==171){
        auto after=editor->state();studio::Json proof;
        proof["selectedTwo"]=editor->selected_channels[0] && editor->selected_channels[5];
        proof["selectedKey"]=engine.document.curve(6,0).keys.size()==4 && engine.document.curve(6,5).keys.size()==4;
        proof["unselectedDraftPreserved"]=engine.document.draft.count({6,1})==1;
        proof["oneUndo"]=after["undo"].get<int>()==baseline["undo"].get<int>()+1;
        editor->command({{"op","undo"}});proof["undoRestores"]=editor->state()["joints"]==baseline["joints"];
        write_text(output_directory+"/native-panels-proof.json",proof.dump(2));
        editor->command({{"op","seek"},{"frame",24}});io.AddKeyEvent(ImGuiKey_W,true);release_key=ImGuiKey_W;
        mouse(rect("Axis orientation"),true);test_step++;hold=0;
      } else if(test_step==172){
        simulated_down=false;test_step++;hold=0;
      } else if(test_step==173){
        mouse(rect("World"),true);test_step++;hold=0;
      } else if(test_step==174){
        simulated_down=false;test_step++;hold=0;
      } else if(test_step==175){
        mouse(rect("Move snap"),true);test_step++;hold=0;
      } else if(test_step==176){
        simulated_down=false;test_step++;hold=0;
      } else if(test_step==177){
        baseline=editor->state();auto p=editor->points[6],q=editor->axes[6][0];
        drag_origin={p.x+(q.x-p.x)*.8f,p.y+(q.y-p.y)*.8f};
        mouse(drag_origin,true);test_step++;hold=0;
      } else if(test_step==178){
        auto p=editor->points[6],q=editor->axes[6][0];simulated_position={drag_origin.x+(q.x-p.x)*.37f,drag_origin.y+(q.y-p.y)*.37f};test_step++;hold=0;
      } else if(test_step==179){
        first=editor->state();capture_path=output_directory+"/native-world-move.png";simulated_down=false;test_step++;hold=0;
      } else if(test_step==180){
        auto proof=studio::Json::parse(read_text(output_directory+"/native-panels-proof.json"));
        float dx=first["world"][6][12].get<float>()-baseline["world"][6][12].get<float>();
        proof["worldCombo"]=editor->axis_space==1;proof["moveSnapCheckbox"]=editor->move_snap;
        proof["liveWorldMove"]=first["dragAxis"]==0 && first["meshProbe"]!=baseline["meshProbe"];
        proof["snapInterval"]=std::abs(dx/.1f-std::round(dx/.1f))<.001f;
        proof["worldDirection"]=std::abs(first["world"][6][13].get<float>()-baseline["world"][6][13].get<float>())<.0001f;
        proof["continuousRelease"]=editor->state()["meshProbe"]==first["meshProbe"];
        editor->command({{"op","undo"}});proof["moveUndo"]=editor->state()["meshProbe"]==baseline["meshProbe"];
        write_text(output_directory+"/native-panels-proof.json",proof.dump(2));
        io.AddKeyEvent(ImGuiKey_E,true);release_key=ImGuiKey_E;test_step++;hold=0;
      } else if(test_step==181){
        mouse(rect("Rotate snap"),true);test_step++;hold=0;
      } else if(test_step==182){
        simulated_down=false;test_step++;hold=0;
      } else if(test_step==183){
        baseline=editor->state();int index=0;float best=-1;
        for(int i=0;i<128;i++){
          auto p=baseline["screenRings"][0][i];float clearance=1e9f;
          for(int a=1;a<3;a++)for(auto &q:baseline["screenRings"][a])
            clearance=std::min(clearance,std::hypot(p[0].get<float>()-q[0].get<float>(),p[1].get<float>()-q[1].get<float>()));
          if(clearance>best){best=clearance;index=i;}
        }
        auto a=baseline["screenRings"][0][index],z=baseline["screenRings"][0][(index+12)%128];
        drag_origin={z[0].get<float>(),z[1].get<float>()};
        mouse({a[0].get<float>(),a[1].get<float>()},true);test_step++;hold=0;
      } else if(test_step==184){
        simulated_position=drag_origin;test_step++;hold=0;
      } else if(test_step==185){
        first=editor->state();capture_path=output_directory+"/native-world-rotate.png";
        io.AddKeyEvent(ImGuiKey_Escape,true);release_key=ImGuiKey_Escape;test_step++;hold=0;
      } else if(test_step==186){
        simulated_down=false;test_step++;hold=0;
      } else if(test_step==187){
        auto proof=studio::Json::parse(read_text(output_directory+"/native-panels-proof.json"));
        proof["rotateSnapCheckbox"]=editor->rotate_snap;
        proof["liveWorldRotate"]=first["dragAxis"]==0 && first["meshProbe"]!=baseline["meshProbe"];
        auto u=baseline["world"][6],v=first["world"][6];
        proof["rotationSnapThirtyDegrees"]=std::abs(v[8].get<float>()-u[8].get<float>())<.001f && std::abs(v[9].get<float>()-(std::cos(.5235987756f)*u[9].get<float>()-std::sin(.5235987756f)*u[10].get<float>()))<.001f;
        proof["rotateEscapeRestores"]=editor->state()["meshProbe"]==baseline["meshProbe"];
        write_text(output_directory+"/native-panels-proof.json",proof.dump(2));
        editor->axis_space=0;editor->move_snap=false;editor->rotate_snap=false;test_step++;hold=0;
      } else if(test_step>=188&&test_step<=237){
        int step=test_step-188;
        if(step==0){editor->new_shot("industrial-robot-arm-rigged");capture_path=output_directory+"/native-menu-start.png";mouse(rect("Menu Modeling"),true);}
        if(step==1||step==3||step==10||step==12||step==15||step==17||step==20||step==22||step==31||step==33||step==36||step==38)simulated_down=false;
        if(step==2)mouse(rect("Menu Modeling Toolkit"),true);
        if(step==4){vertex_base=editor->state();drag_origin=rect("Vertex X");mouse(drag_origin,true);}
        if(step==5){mouse({drag_origin.x+15,drag_origin.y},true);capture_path=output_directory+"/native-vertex-first.png";}
        if(step==6){first=editor->state();capture_path=output_directory+"/native-vertex-second.png";mouse({drag_origin.x+45,drag_origin.y},true);}
        if(step==7){second=editor->state();simulated_down=false;}
        if(step==8){auto now=editor->state();menu_proof["vertexLive"]=first["vertexPosition"]!=vertex_base["vertexPosition"]&&second["vertexPosition"]!=first["vertexPosition"];menu_proof["vertexRelease"]=now["vertexPosition"]==second["vertexPosition"];menu_proof["oneVertexUndo"]=now["undo"].get<int>()==vertex_base["undo"].get<int>()+1;}
        if(step==9)mouse(rect("Menu Edit"),true);
        if(step==11)mouse(rect("Menu Undo"),true);
        if(step==13){menu_proof["menuUndo"]=editor->state()["vertexPosition"]==vertex_base["vertexPosition"];editor->command({{"op","redo"}});editor->modeling_open=false;}
        if(step==14)mouse(rect("Menu Rendering"),true);
        if(step==16)mouse(rect("Menu Texture Assets"),true);
        if(step==18){mouse(rect("Texture fabric"),true);}
        if(step==19){simulated_down=false;capture_path=output_directory+"/native-fabric.png";}
        if(step==20){menu_proof["textureMenu"]=engine.document.rendering["texture"]=="fabric";editor->import_texture();menu_proof["nativePNGDecode"]=engine.document.rendering["texture"]=="custom";editor->textures_open=false;mouse(rect("Menu Rendering"),true);}
        if(step==21)simulated_down=false;
        if(step==22)mouse(rect("Menu Lights"),true);
        if(step==23)simulated_down=false;
        if(step==24)mouse(rect("Add point"),true);
        if(step==25)simulated_down=false;
        if(step==26){light_base=editor->state();drag_origin=rect("Light Position X");mouse(drag_origin,true);}
        if(step==27){mouse({drag_origin.x+15,drag_origin.y},true);capture_path=output_directory+"/native-shadow-first.png";}
        if(step==28){first=editor->state();capture_path=output_directory+"/native-shadow-second.png";mouse({drag_origin.x+45,drag_origin.y},true);}
        if(step==29){second=editor->state();simulated_down=false;}
        if(step==30){auto now=editor->state();menu_proof["pointShadowIntermediate"]=first["shadowMask"]!=light_base["shadowMask"]&&second["shadowMask"]!=first["shadowMask"];menu_proof["pointShadowRelease"]=now["shadowMask"]==second["shadowMask"];menu_proof["oneLightUndo"]=now["undo"].get<int>()==light_base["undo"].get<int>()+1;editor->command({{"op","undo"}});}
        if(step==31){menu_proof["lightUndo"]=editor->state()["shadowMask"]==light_base["shadowMask"];editor->command({{"op","redo"}});editor->lights_open=false;menu_test_save=true;mouse(rect("Menu File"),true);}
        if(step==32)simulated_down=false;
        if(step==33)mouse(rect("Menu Save project"),true);
        if(step==34)simulated_down=false;
        if(step==35){auto data=studio::Json::parse(read_text(output_directory+"/native-menu.animation.json"));auto before=editor->state();editor->load_project(data);menu_test_save=false;menu_proof["savedReopen"]=editor->state()["vertexPosition"]==before["vertexPosition"]&&engine.document.rendering==data["rendering"]&&engine.document.lights==data["lights"];mouse(rect("Menu Window"),true);}
        if(step==36)simulated_down=false;
        if(step==37)mouse(rect("Menu Restore workspace"),true);
        if(step==38)simulated_down=false;
        if(step==39){editor->lights_open=true;editor->light_selected=0;}
        if(step==40){light_base=editor->state();drag_origin=rect("Light Direction X");mouse(drag_origin,true);}
        if(step==41){mouse({drag_origin.x+15,drag_origin.y},true);capture_path=output_directory+"/native-direction-first.png";}
        if(step==42){first=editor->state();capture_path=output_directory+"/native-direction-second.png";mouse({drag_origin.x+45,drag_origin.y},true);}
        if(step==43){second=editor->state();simulated_down=false;}
        if(step==44){menu_proof["directionShadowIntermediate"]=first["shadowMask"]!=light_base["shadowMask"]&&second["shadowMask"]!=first["shadowMask"];menu_proof["directionRelease"]=editor->state()["shadowMask"]==second["shadowMask"];editor->command({{"op","undo"}});}
        if(step==45){menu_proof["directionUndo"]=editor->state()["shadowMask"]==light_base["shadowMask"];editor->command({{"op","redo"}});}
        if(step==46){editor->lights_open=false;capture_path=output_directory+"/native-menu-final.png";}
        if(step==48)write_text(output_directory+"/native-menu-proof.json",menu_proof.dump(2));
        test_step++;hold=0;
      } else if (test_step == 238) {
        editor->load_project(studio::Json::parse(read_text(project_path)));
        write_text(output_directory+"/native-export-project.animation.json",engine.document.save().dump(2));
        start_export();
        test_step++;
        hold = 0;
      }
    }
    if (self_test) {
      io.ConfigInputTrickleEventQueue = false;
      // The smoke test owns its input stream, including focus, even if the
      // owner is using another window while the offscreen Metal run proceeds.
      io.AddFocusEvent(simulated_focus);
      io.AddMousePosEvent(simulated_position.x, simulated_position.y);
      io.AddMouseButtonEvent(0, simulated_down);
    }
    ImGui::NewFrame();
    editor->draw(io.DeltaTime);
    ImGui::Render();
    sync_panel_windows();
    auto buffer = [self.queue commandBuffer];
    descriptor.colorAttachments[0].clearColor = MTLClearColorMake(.08, .1, .13, 1);
    if(drawable||self_test){auto encoder=[buffer renderCommandEncoderWithDescriptor:descriptor];ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(),buffer,encoder);[encoder endEncoding];if(drawable)[buffer presentDrawable:drawable];}
    if(exporting){
      export_frame=export_sequence->frame();
      editor->command({{"op","seek"},{"frame",export_frame}});
      if(self_test&&std::getenv("STUDIO_EXPORT_DELAY_MS"))[NSThread sleepForTimeInterval:std::max(0.,std::atof(std::getenv("STUDIO_EXPORT_DELAY_MS")))/1000.];
      ImDrawList list(ImGui::GetDrawListSharedData());ImDrawData data;
      try{editor->render_scene(list,data,scene_width,scene_height);}catch(const std::exception &error){
        exporting=false;if(writer)[writer cancelWriting];writer=nil;
        if(export_original){engine.document=std::move(*export_original);export_original.reset();editor->asset.pose(engine.document);}
        export_sequence.reset();editor->input_locked=false;engine.playing=export_original_playing;editor->status=std::string("Render failed (no fallback): ")+error.what();
        write_text(output_directory+"/native-video-status.json",studio::Json{{"completed",false},{"error",editor->status}}.dump(2));return;
      }
      auto encoder=[buffer renderCommandEncoderWithDescriptor:scene_pass()];ImGui_ImplMetal_RenderDrawData(&data,buffer,encoder);[encoder endEncoding];
    }
    [buffer commit];
    if(!capture_path.empty()&&(drawable||self_test)){[buffer waitUntilCompleted];save_png(self_test?regression_target:drawable.texture,capture_path);capture_path.clear();}
    static int telemetry = 0;
    if (++telemetry % 6 == 0)
      {auto state=editor->state();state["openedProject"]=opened_project;state["beforeOpenBackup"]=open_backup;state["recoveryPath"]=recovery_path;state["pid"]=int(getpid());state["bundle"]=std::string(NSBundle.mainBundle.bundlePath.UTF8String);write_text(self_test?output_directory+"/native-live-state.json":"/private/tmp/animation-native-state.json", state.dump());}
    if(exporting){
      [buffer waitUntilCompleted];
      try{
        if(buffer.status!=MTLCommandBufferStatusCompleted)throw std::runtime_error("Scene GPU submission failed");
        const int width=scene_width,height=scene_height;
        if(!writer){
          NSError *error=nil;writer=[[AVAssetWriter alloc] initWithURL:[NSURL fileURLWithPath:@(export_partial.c_str())] fileType:AVFileTypeQuickTimeMovie error:&error];
          if(!writer)throw std::runtime_error(error.localizedDescription.UTF8String);
          video_input=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{AVVideoCodecKey:AVVideoCodecTypeH264,AVVideoWidthKey:@(width),AVVideoHeightKey:@(height),AVVideoCompressionPropertiesKey:@{AVVideoAverageBitRateKey:@(scene_height==1080?24000000:6000000),AVVideoExpectedSourceFrameRateKey:@(export_sequence->fps()),AVVideoMaxKeyFrameIntervalKey:@(export_sequence->fps()*2)}}];
          video_input.expectsMediaDataInRealTime=NO;video_input.mediaTimeScale=export_sequence->fps();
          pixel_adaptor=[AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:video_input sourcePixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),(id)kCVPixelBufferWidthKey:@(width),(id)kCVPixelBufferHeightKey:@(height),(id)kCVPixelBufferMetalCompatibilityKey:@YES}];
          if(![writer canAddInput:video_input])throw std::runtime_error("MOV encoder rejected the video track");
          [writer addInput:video_input];if(![writer startWriting])throw std::runtime_error(writer.error.localizedDescription.UTF8String);[writer startSessionAtSourceTime:kCMTimeZero];
        }
        if(writer.status==AVAssetWriterStatusFailed)throw std::runtime_error(writer.error.localizedDescription.UTF8String);
        if(video_input.readyForMoreMediaData){
          CVPixelBufferRef pixel=nullptr;auto result=CVPixelBufferPoolCreatePixelBuffer(nullptr,pixel_adaptor.pixelBufferPool,&pixel);
          if(result!=kCVReturnSuccess||!pixel)throw std::runtime_error("Cannot allocate MOV frame buffer");
          CVPixelBufferLockBaseAddress(pixel,0);[scene_target() getBytes:CVPixelBufferGetBaseAddress(pixel) bytesPerRow:CVPixelBufferGetBytesPerRow(pixel) fromRegion:MTLRegionMake2D(0,0,width,height) mipmapLevel:0];CVPixelBufferUnlockBaseAddress(pixel,0);
          bool accepted=[pixel_adaptor appendPixelBuffer:pixel withPresentationTime:CMTimeMake(export_frame-1,export_sequence->fps())];CVPixelBufferRelease(pixel);
          if(!accepted)throw std::runtime_error(writer.error?writer.error.localizedDescription.UTF8String:"MOV encoder did not accept the frame");
          if(self_test){export_trace.push_back({{"sourceFrame",export_frame},{"timestampNumerator",export_frame-1},{"timestampDenominator",export_sequence->fps()},{"gpuComplete",true},{"renderEngine",engine.document.rendering.value("engine",std::string("Preview"))},{"rayMs",editor->ray_ms},{"rayBackend",engine.document.rendering.value("rayBackend",std::string("CPU"))},{"size",{scene_width,scene_height}},{"meshProbe",editor->asset.probes()},{"framing",editor->framing()}});if(export_only_test&&(export_frame==1||export_frame==126||export_frame==147||export_frame==142||export_frame==166||export_frame==288))save_png(scene_target(),output_directory+"/scene-frame-"+std::to_string(export_frame)+".png");}
          export_sequence->accept(export_frame);editor->status="Exporting scene "+std::to_string(export_sequence->accepted())+" / "+std::to_string(export_sequence->count());
        }
        if(export_sequence->complete()){
          const int count=export_sequence->count(),fps=export_sequence->fps();const std::string final_path=export_target,partial_path=export_partial;
          exporting=false;[writer endSessionAtSourceTime:CMTimeMake(count,fps)];[video_input markAsFinished];
          if(self_test)write_text(output_directory+"/native-export-trace.json",export_trace.dump());
          engine.document=std::move(*export_original);export_original.reset();editor->asset.pose(engine.document);export_sequence.reset();
          AVAssetWriter *finished=writer;writer=nil;
          [finished finishWritingWithCompletionHandler:^{
            bool ok=finished.status==AVAssetWriterStatusCompleted;
            if(ok){std::error_code error;std::filesystem::rename(partial_path,final_path,error);ok=!error;}
            write_text(output_directory+"/native-video-status.json",studio::Json{{"wallSeconds",std::chrono::duration<double>(std::chrono::steady_clock::now()-export_started).count()},{"initializationMs",ray_initialization_ms},{"metalDevice",std::string(metal_device.name.UTF8String)},{"supportsRaytracing",bool(metal_device.supportsRaytracing)},{"dedicatedRTUsed",false},{"completed",ok},{"frames",count},{"fps",fps},{"width",scene_width},{"height",scene_height},{"sceneOnly",true},{"file",final_path}}.dump(2));
            dispatch_async(dispatch_get_main_queue(),^{editor->input_locked=false;engine.playing=export_original_playing;editor->status=ok?"Exported scene MOV":"MOV finalization failed";});
          }];
        }
      }catch(const std::exception &error){
        exporting=false;[writer cancelWriting];writer=nil;
        if(export_original){engine.document=std::move(*export_original);export_original.reset();editor->asset.pose(engine.document);}export_sequence.reset();editor->input_locked=false;engine.playing=export_original_playing;editor->status=error.what();
        write_text(output_directory+"/native-video-status.json",studio::Json{{"completed",false},{"error",error.what()}}.dump(2));
      }
    }
  }
}
@end
int main(int argc, char **argv) {
  @autoreleasepool {
    for (int i = 1; i < argc; i++) {
      if (std::string(argv[i]) == "--document-open-test")
        document_open_test=self_test=true;
      else if (std::string(argv[i]) == "--self-test")
        self_test = true;
      else if (std::string(argv[i]) == "--output" && i + 1 < argc)
        output_directory = argv[++i];
      else if (std::string(argv[i]) == "--look-through-render-camera")
        look_through_render_camera = true;
      else if (std::string(argv[i]) == "--recovery" && i + 1 < argc)
        recovery_path = argv[++i];
      else if (std::string(argv[i]) == "--project" && i + 1 < argc)
        project_path = argv[++i];
    }
    if (output_directory.empty())
      output_directory = std::string(NSHomeDirectory().UTF8String) + "/Movies/Animation Studio";
    std::filesystem::create_directories(output_directory);
    [StudioApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    export_only_test=std::getenv("STUDIO_EXPORT_TEST")!=nullptr;if(export_only_test)self_test=true;
    metal_device = MTLCreateSystemDefaultDevice();
    if (!metal_device)
      return 2;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    main_context=ImGui::GetCurrentContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FrameRounding = 3;
    ImGui_ImplMetal_Init(metal_device);
    std::string resources = NSBundle.mainBundle.resourcePath.UTF8String;
    studio::ui::apply_theme(resources + "/assets/fonts/InterVariable.ttf");
    editor = std::make_unique<studio::Editor>(engine, resources + "/assets/meshes");
    editor->gpu_backend=std::string("Metal compute MSL: ")+metal_device.name.UTF8String;
    editor->gpu_raytrace=metal_raytrace;
    editor->new_shot("industrial-robot-arm-rigged");
    if (!project_path.empty())
      editor->load_project(studio::Json::parse(read_text(project_path)));
    if (look_through_render_camera && !engine.document.cameras.empty()) {
      editor->view_camera = engine.document.render_camera;
      editor->resolution_gate = true;
    }
    std::string recovery = self_test?output_directory+"/recovery.json":std::string(NSHomeDirectory().UTF8String) +
                           "/Library/Application Support/Animation Studio/recovery.json";
    if (!recovery_path.empty()) recovery = recovery_path;
    recovery_path=recovery;
    std::filesystem::create_directories(std::filesystem::path(recovery).parent_path());
    if (self_test) {
      write_text(output_directory + "/native-open-state.json", editor->state().dump(2));
      write_text(output_directory + "/native-roundtrip.animation.json", engine.document.save().dump(2));
    }
    editor->save_file = [](const std::string &data) {
      auto path = choose_path(true);
      if (!path.empty()) {
        write_text(path, data);
        if (self_test)
          write_text(output_directory + "/native-save-state.json", editor->state().dump(2));
        editor->status = "Saved " + path;
      }
    };
    editor->open_file = []() {
      auto path = choose_path(false);
      if (!path.empty())
        open_project(path,"File Open");
    };
    editor->save_recovery = [recovery](const std::string &data) { write_text(recovery, data); };
    editor->import_model_file=[](){
      NSURL *url=nil;
      if(self_test&&std::getenv("STUDIO_IMPORT_FILE")){if(std::string(std::getenv("STUDIO_IMPORT_FILE"))=="__cancel__"){editor->status="Import canceled";return;}url=[NSURL fileURLWithPath:@(std::getenv("STUDIO_IMPORT_FILE"))];}
      else{NSOpenPanel *panel=[NSOpenPanel openPanel];panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"glb" conformingToType:UTTypeData]];panel.allowsMultipleSelection=NO;panel.canChooseDirectories=NO;if([panel runModal]!=NSModalResponseOK){editor->status="Import canceled";return;}url=panel.URL;}
      NSData *bytes=[NSData dataWithContentsOfURL:url];
      if(!bytes||bytes.length>8*1024*1024){editor->status="Choose a readable GLB file up to 8 MB";editor->import_notice=editor->status;return;}
      const auto *data=static_cast<const unsigned char*>(bytes.bytes);editor->import_glb(std::vector<unsigned char>(data,data+bytes.length),url.lastPathComponent.UTF8String);
    };
    editor->restore_recovery = [recovery]() {
      try {
        editor->load_project(studio::Json::parse(read_text(recovery)));
      } catch (const std::exception &e) {
        editor->status = e.what();
      }
    };
    editor->import_texture = []() {
      NSURL *url;
      if(self_test)url=[NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"assets/textures/checker.png"];
      else {NSOpenPanel *panel=[NSOpenPanel openPanel];if([panel runModal]!=NSModalResponseOK)return;url=panel.URL;}
      try {
        NSData *data=[NSData dataWithContentsOfURL:url];
        const unsigned char signature[]={137,80,78,71,13,10,26,10};
        if(data.length<8||data.length>8*1024*1024||memcmp(data.bytes,signature,8))throw std::runtime_error("Choose a valid PNG image (maximum 8 MB)");
        NSBitmapImageRep *image=[NSBitmapImageRep imageRepWithData:data];
        if(!image||image.pixelsWide<1||image.pixelsHigh<1||image.pixelsWide>512||image.pixelsHigh>512)throw std::runtime_error("PNG maximum size is 512 x 512");
        std::string pixels;pixels.reserve(image.pixelsWide*image.pixelsHigh*8);const char *hex="0123456789abcdef";
        for(int y=0;y<image.pixelsHigh;y++)for(int x=0;x<image.pixelsWide;x++){
          NSColor *color=[[image colorAtX:x y:y] colorUsingColorSpace:NSColorSpace.deviceRGBColorSpace];
          for(CGFloat v:{color.redComponent,color.greenComponent,color.blueComponent,color.alphaComponent}){int b=int(std::round(v*255));pixels+=hex[(b>>4)&15];pixels+=hex[b&15];}
        }
        editor->command({{"op","renderSettings"},{"settings",{{"texture","custom"},{"mode","Textured"},{"width",int(image.pixelsWide)},{"height",int(image.pixelsHigh)},{"pixels",pixels}}}});
      }catch(const std::exception &e){editor->status=e.what();}
    };
    editor->export_video = []() { dispatch_async(dispatch_get_main_queue(),^{start_export();}); };
    editor->export_scene_glb=[](){dispatch_async(dispatch_get_main_queue(),^{
      std::string temporary;
      try{
        std::string path;
        if(self_test&&std::getenv("STUDIO_GLB_PATH")){path=std::getenv("STUDIO_GLB_PATH");if(path=="__cancel__"){editor->status="GLB export canceled";return;}}
        else{NSSavePanel *panel=[NSSavePanel savePanel];panel.nameFieldStringValue=@"shot.glb";panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"glb"]];if([panel runModal]!=NSModalResponseOK){editor->status="GLB export canceled";return;}path=panel.URL.path.UTF8String;}
        auto &a=editor->asset;a.pose(engine.document);auto bytes=studio::export_glb(engine.document,{a.rest,a.normals,a.indices,a.owners,a.weights,a.colors});
        temporary=path+".partial-"+std::string(NSUUID.UUID.UUIDString.UTF8String);
        std::ofstream file(temporary,std::ios::binary);file.exceptions(std::ios::failbit|std::ios::badbit);file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());file.close();std::filesystem::rename(temporary,path);
        editor->status="Exported scene GLB: "+path;
      }catch(const std::exception&e){if(!temporary.empty()){std::error_code ignored;std::filesystem::remove(temporary,ignored);}editor->status=std::string("GLB export failed: ")+e.what();}
    });};
    StudioAppDelegate *app_delegate=[StudioAppDelegate new];
    NSApp.delegate=app_delegate;
    NSWindow *window = [[NSWindow alloc]
        initWithContentRect:NSMakeRect(120, 100, 1440, 1000)
                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                            NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable
                    backing:NSBackingStoreBuffered
                      defer:NO];
    window.title = @"Animation Studio Native — C++ / Metal / Dear ImGui";
    window.contentViewController = [StudioController new];
    install_editor_chrome(window, !self_test);
    editor->platform_dark=[](){return [[NSApp.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameDarkAqua,NSAppearanceNameAqua]] isEqualToString:NSAppearanceNameDarkAqua];};
    NSUserDefaults *preferences=(self_test||std::getenv("STUDIO_WORKSPACE_TEST")||std::getenv("STUDIO_WORKSPACE_RESTORE")||std::getenv("STUDIO_JOINT_AUDIT"))?[[NSUserDefaults alloc]initWithSuiteName:@"studio.animation.workspace-test"]:NSUserDefaults.standardUserDefaults;
    editor->save_preferences=[preferences](const std::string&text){[preferences setObject:@(text.c_str()) forKey:@"studio-workspace-preferences-v1"];};
    if(!self_test){NSString *stored=[preferences stringForKey:@"studio-workspace-preferences-v1"];if(stored)try{editor->load_preferences(studio::Json::parse(stored.UTF8String));}catch(const std::exception&e){editor->status=std::string("Preferences reset: ")+e.what();}}
    [NSTimer scheduledTimerWithTimeInterval:.1 repeats:YES block:^(NSTimer*){sync_panel_windows();bool dark=editor->appearance==0||(editor->appearance==2&&editor->platform_dark());window.appearance=[NSAppearance appearanceNamed:dark?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];editor->persist_preferences();}];
    if(self_test)[window orderBack:nil];else{[window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];}
    if(const char *probe=std::getenv("STUDIO_CHROME_PROOF")){std::string path=probe;dispatch_after(dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC),dispatch_get_main_queue(),^{verify_editor_chrome(window,path.c_str());});}
    start_workspace_probe(window);
    start_joint_audit(window);
    [NSApp run];
    return 0;
  }
}

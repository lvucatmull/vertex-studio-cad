// AppKit windows own presentation contexts; the Editor and Engine stay shared.
static ImGuiContext *main_context;
static bool application_terminating=false;
static std::map<NSInteger,ImGuiContext*> window_contexts;
@interface StudioApplication : NSApplication
@end
@implementation StudioApplication
- (void)terminate:(id)sender {editor->persist_preferences();application_terminating=true;[super terminate:sender];}
- (void)sendEvent:(NSEvent*)event {
  auto found=window_contexts.find(event.window.windowNumber);
  ImGui::SetCurrentContext(found==window_contexts.end()?main_context:found->second);
  [super sendEvent:event];
  ImGui::SetCurrentContext(main_context);
}
@end
@interface StudioPanelController : NSViewController <MTKViewDelegate,NSWindowDelegate>
@property(nonatomic) int feature;
@property(nonatomic) ImGuiContext *context;
@property(nonatomic,strong) id<MTLCommandQueue> queue;
@property(nonatomic,strong) NSString *capture;
- (void)initializeContext;
- (void)disposeContext;
@end
@implementation StudioPanelController
- (void)loadView {
  MTKView *view=[[MTKView alloc]initWithFrame:NSMakeRect(0,0,460,620) device:metal_device];
  view.framebufferOnly=NO;view.preferredFramesPerSecond=30;view.delegate=self;self.view=view;self.queue=[metal_device newCommandQueue];
}
- (void)initializeContext {
  self.context=ImGui::CreateContext();ImGui::SetCurrentContext(self.context);ImGui::GetIO().IniFilename=nullptr;ImGui::GetIO().ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
  studio::ui::apply_theme(std::string(NSBundle.mainBundle.resourcePath.UTF8String)+"/assets/fonts/InterVariable.ttf");
  ImGui_ImplMetal_Init(metal_device);ImGui_ImplOSX_Init(self.view);
  window_contexts[self.view.window.windowNumber]=self.context;
  ImGui::SetCurrentContext(main_context);
}
- (BOOL)windowShouldClose:(NSWindow*)sender {return editor->edit_available();}
- (void)windowWillClose:(NSNotification*)notification {if(!application_terminating){editor->feature_open(self.feature)=false;editor->persist_preferences();}}
- (void)windowDidMove:(NSNotification*)notification {[self storeFrame];}
- (void)windowDidResize:(NSNotification*)notification {[self storeFrame];}
- (void)storeFrame {
  NSWindow *window=self.view.window;if(!window)return;auto &p=editor->placements[self.feature];NSRect r=window.frame;p.x=r.origin.x;p.y=r.origin.y;p.w=window.contentView.bounds.size.width;p.h=window.contentView.bounds.size.height;
}
- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size {}
- (void)drawInMTKView:(MTKView*)view {
  if(!self.context)return;
  @autoreleasepool {
    ImGui::SetCurrentContext(self.context);
    auto descriptor=view.currentRenderPassDescriptor;auto drawable=view.currentDrawable;
    if(descriptor&&drawable){
      ImGui_ImplMetal_NewFrame(descriptor);ImGui_ImplOSX_NewFrame(view);ImGui::NewFrame();
      editor->draw_surface(self.feature);ImGui::Render();
      auto buffer=[self.queue commandBuffer];auto encoder=[buffer renderCommandEncoderWithDescriptor:descriptor];
      ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(),buffer,encoder);[encoder endEncoding];[buffer presentDrawable:drawable];[buffer commit];
      if(self.capture){[buffer waitUntilCompleted];save_png(drawable.texture,self.capture.UTF8String);self.capture=nil;}
    }
    ImGui::SetCurrentContext(main_context);
  }
}
- (void)disposeContext {
  ((MTKView*)self.view).paused=YES;((MTKView*)self.view).delegate=nil;
  window_contexts.erase(self.view.window.windowNumber);
  ImGui::SetCurrentContext(self.context);ImGui_ImplOSX_Shutdown();ImGui_ImplMetal_Shutdown();ImGui::DestroyContext(self.context);self.context=nullptr;ImGui::SetCurrentContext(main_context);
}
@end
static NSMutableDictionary<NSNumber*,NSWindow*> *panel_windows;
// Retain at most one presentation context per feature. User textures can be shared
// with the main Metal context, so docking must not invalidate their GPU handles.
static NSMutableDictionary<NSNumber*,NSWindow*> *parked_panel_windows;
static void sync_panel_windows(){
  if(!editor->native_chrome)return;
  if(!panel_windows){panel_windows=[NSMutableDictionary new];parked_panel_windows=[NSMutableDictionary new];}
  for(int i=0;i<studio::Editor::feature_count;i++){
    NSNumber *key=@(i);NSWindow *window=panel_windows[key];bool wanted=editor->feature_open(i)&&editor->placements[i].detached;
    if(wanted&&!window){
      window=parked_panel_windows[key];
      if(window){
        auto &p=editor->placements[i];[window setContentSize:NSMakeSize(p.w,p.h)];[window setFrameOrigin:NSMakePoint(p.x,p.y)];
        NSScreen *target=NSScreen.mainScreen;for(NSScreen *screen in NSScreen.screens)if(NSIntersectsRect(window.frame,screen.visibleFrame)){target=screen;break;}
        [window setFrame:[window constrainFrameRect:window.frame toScreen:target] display:NO];
        [parked_panel_windows removeObjectForKey:key];panel_windows[key]=window;((MTKView*)window.contentView).paused=NO;window.delegate=(StudioPanelController*)window.contentViewController;[window orderFront:nil];window_contexts[window.windowNumber]=((StudioPanelController*)window.contentViewController).context;continue;
      }
      auto &p=editor->placements[i];NSRect rect=NSMakeRect(p.x,p.y,p.w,p.h);
      // Restore onto an available display after monitor removal.
      bool intersects=false;for(NSScreen *screen in NSScreen.screens)if(NSIntersectsRect(rect,screen.visibleFrame))intersects=true;
      if(!intersects)rect.origin=NSMakePoint(NSScreen.mainScreen.visibleFrame.origin.x+80,NSScreen.mainScreen.visibleFrame.origin.y+80);
      window=[[NSWindow alloc]initWithContentRect:rect styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
      window.releasedWhenClosed=NO;window.title=@(editor->feature_name(i));window.minSize=NSMakeSize(340,280);
      StudioPanelController *controller=[StudioPanelController new];controller.feature=i;window.contentViewController=controller;window.delegate=controller;[controller initializeContext];panel_windows[key]=window;[window orderFront:nil];
    }else if(!wanted&&window){
      StudioPanelController *controller=(StudioPanelController*)window.contentViewController;
      ((MTKView*)controller.view).paused=YES;window.delegate=nil;[window close];parked_panel_windows[key]=window;[panel_windows removeObjectForKey:key];
    }
    if(window){bool dark=editor->appearance==0||(editor->appearance==2&&editor->platform_dark());window.appearance=[NSAppearance appearanceNamed:dark?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];}
  }
}

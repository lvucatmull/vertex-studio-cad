// AppKit presentation only: command behavior and state belong to the shared editor.
@interface StudioChrome : NSObject <NSMenuItemValidation, NSToolbarDelegate, NSMenuDelegate, NSToolbarItemValidation>
@end
@implementation StudioChrome
- (void)invoke:(id)sender {
  auto commands=editor->menu_commands();auto index=[sender tag];
  if(index>=0&&index<commands.size()&&commands[index].enabled)commands[index].run();
}
- (BOOL)validateMenuItem:(NSMenuItem*)item {
  auto commands=editor->menu_commands();auto index=item.tag;if(index<0||index>=commands.size())return NO;
  auto &c=commands[index];item.state=c.selected?NSControlStateValueOn:NSControlStateValueOff;
  // Give text editing to the ImGui text receiver; bare tool keys must type normally.
  bool text=ImGui::GetCurrentContext()&&ImGui::GetIO().WantTextInput;
  return c.enabled&&!(text&&!c.key.empty()&&c.key!=",");
}
- (void)menuNeedsUpdate:(NSMenu*)menu {
  auto commands=editor->menu_commands();for(NSMenuItem *item in menu.itemArray)if(item.target==self){auto &c=commands[item.tag];item.title=@(c.label.c_str());[self validateMenuItem:item];}
}
- (NSArray*)toolbarAllowedItemIdentifiers:(NSToolbar*)toolbar {return [self toolbarDefaultItemIdentifiers:toolbar];}
- (NSArray*)toolbarDefaultItemIdentifiers:(NSToolbar*)toolbar {return @[@"Select",@"Move",@"Rotate",@"Scale",NSToolbarFlexibleSpaceItemIdentifier,@"Play",@"Undo",@"Redo"];}
- (NSToolbarItem*)toolbar:(NSToolbar*)toolbar itemForItemIdentifier:(NSString*)identifier willBeInsertedIntoToolbar:(BOOL)flag {
  auto commands=editor->menu_commands();for(size_t i=0;i<commands.size();i++)if([identifier isEqualToString:@(commands[i].label.c_str())]){
    NSToolbarItem *item=[[NSToolbarItem alloc]initWithItemIdentifier:identifier];item.label=identifier;item.paletteLabel=identifier;item.target=self;item.action=@selector(invoke:);item.tag=i;item.autovalidates=YES;
    NSDictionary *symbols=@{@"Select":@"cursorarrow",@"Move":@"arrow.up.and.down.and.arrow.left.and.right",@"Rotate":@"arrow.trianglehead.clockwise.rotate.90",@"Scale":@"arrow.up.left.and.arrow.down.right",@"Play":@"play.fill",@"Undo":@"arrow.uturn.backward",@"Redo":@"arrow.uturn.forward"};
    item.image=[NSImage imageWithSystemSymbolName:symbols[identifier] accessibilityDescription:identifier];return item;
  }return nil;
}
- (BOOL)validateToolbarItem:(NSToolbarItem*)item {
  auto commands=editor->menu_commands();if(item.tag<0||item.tag>=commands.size())return NO;auto &c=commands[item.tag];item.label=@(c.label.c_str());item.toolTip=@(c.label.c_str());item.bordered=c.selected;return c.enabled;
}
@end
// Let the ImGui text receiver handle letters and editing chords before menu lookup.
@interface StudioMainMenu : NSMenu
@end
@implementation StudioMainMenu
- (BOOL)performKeyEquivalent:(NSEvent*)event {
  if(editor&&ImGui::GetCurrentContext()&&ImGui::GetIO().WantTextInput&&!([event.charactersIgnoringModifiers isEqualToString:@","]&&(event.modifierFlags&NSEventModifierFlagCommand)))return NO;
  return [super performKeyEquivalent:event];
}
@end
static StudioChrome *studio_chrome;
static void install_editor_chrome(NSWindow *window,bool enabled){
  if(!enabled)return;editor->native_chrome=true;editor->panel_visible[0]=false;studio_chrome=[StudioChrome new];
  NSMenu *root=[StudioMainMenu new];NSMenuItem *app=[NSMenuItem new];[root addItem:app];app.submenu=[NSMenu new];
  [app.submenu addItemWithTitle:@"Quit Animation Studio" action:@selector(terminate:) keyEquivalent:@"q"];
  auto commands=editor->menu_commands();NSMutableDictionary<NSString*,NSMenu*> *menus=[NSMutableDictionary new];
  for(size_t i=0;i<commands.size();i++){
    auto &c=commands[i];NSString *path=@(c.menu.c_str());NSMenu *parent=root;NSString *prefix=@"";
    for(NSString *component in [path componentsSeparatedByString:@"/"]){prefix=prefix.length?[prefix stringByAppendingFormat:@"/%@",component]:component;
      if(!menus[prefix]){NSMenuItem *group=[[NSMenuItem alloc]initWithTitle:component action:nil keyEquivalent:@""];group.submenu=[[NSMenu alloc]initWithTitle:component];group.submenu.delegate=studio_chrome;[parent addItem:group];menus[prefix]=group.submenu;}parent=menus[prefix];}
    NSMenuItem *item=[[NSMenuItem alloc]initWithTitle:@(c.label.c_str()) action:@selector(invoke:) keyEquivalent:@(c.key.c_str())];
    item.target=studio_chrome;item.tag=i;
    bool tool=c.menu=="Edit"&&(c.key=="q"||c.key=="w"||c.key=="e"||c.key=="r");
    item.keyEquivalentModifierMask=(tool||c.key==" ")?0:NSEventModifierFlagCommand;
    if(c.key=="Z"){item.keyEquivalent=@"z";item.keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagShift;}
    if(c.label=="Settings...")parent=app.submenu;
    [parent addItem:item];
  }
  NSApp.mainMenu=root;
  NSToolbar *toolbar=[[NSToolbar alloc]initWithIdentifier:@"StudioTools"];toolbar.delegate=studio_chrome;toolbar.displayMode=NSToolbarDisplayModeIconAndLabel;toolbar.allowsUserCustomization=NO;
  window.toolbar=toolbar;window.toolbarStyle=NSWindowToolbarStyleUnifiedCompact;window.titleVisibility=NSWindowTitleHidden;
  window.minSize=NSMakeSize(860,600);window.collectionBehavior|=NSWindowCollectionBehaviorFullScreenPrimary;
}

// Opt-in integration probe runs against real NSMenuItems/NSToolbarItems, never existing instances.
static void verify_editor_chrome(NSWindow *window,const char *path){
  studio::Json proof;auto saved=editor->engine.document.save();
  auto find=[&](const char *label)->NSMenuItem*{for(NSMenuItem *group in NSApp.mainMenu.itemArray)for(NSMenuItem *item in group.submenu.itemArray)if([item.title isEqualToString:@(label)])return item;return nil;};
  auto perform=[&](const char *label){NSMenuItem *item=find(label);if(item&&[studio_chrome validateMenuItem:item])[item.menu performActionForItemAtIndex:[item.menu indexOfItem:item]];};
  proof["systemMenu"]=NSApp.mainMenu.numberOfItems==11;
  proof["fileNewOnly"]=[find("New shot").menu.title isEqualToString:@"File"];
  proof["examplesWaveOnly"]=[find("Wave example").menu.title isEqualToString:@"Examples"];
  proof["unifiedToolbar"]=window.toolbar&&window.toolbarStyle==NSWindowToolbarStyleUnifiedCompact;
  perform("Move");proof["moveCommand"]=!editor->select_only&&editor->tool==0;
  perform("Select");proof["selectedState"]=[studio_chrome validateMenuItem:find("Select")]&&find("Select").state==NSControlStateValueOn;
  editor->command({{"op","beginEdit"}});proof["disabledDuringEdit"]=![studio_chrome validateMenuItem:find("New shot")]&&![studio_chrome validateMenuItem:find("Move")];editor->command({{"op","cancelDrag"}});
  bool text=ImGui::GetIO().WantTextInput;ImGui::GetIO().WantTextInput=true;proof["textOwnsToolKeys"]=![studio_chrome validateMenuItem:find("Move")];ImGui::GetIO().WantTextInput=text;
  editor->command({{"op","shot"},{"name","Menu undo probe"}});perform("Undo");proof["undoCommand"]=editor->engine.document.name==saved.at("name").get<std::string>();perform("Redo");proof["redoCommand"]=editor->engine.document.name=="Menu undo probe";
  proof["shortcuts"]=[find("Move").keyEquivalent isEqualToString:@"w"]&&find("Move").keyEquivalentModifierMask==0&&find("Redo").keyEquivalentModifierMask==(NSEventModifierFlagCommand|NSEventModifierFlagShift);
  editor->load_project(saved);editor->view_camera=editor->engine.document.render_camera;perform("Rotate");
  auto key=[&](NSString *text,NSEventModifierFlags flags,unsigned short code){return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags timestamp:0 windowNumber:window.windowNumber context:nil characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:code];};
  proof["toolKeyEvent"]=[NSApp.mainMenu performKeyEquivalent:key(@"w",0,13)]&&editor->tool==0&&!editor->select_only;
  ImGui::GetIO().WantTextInput=true;proof["textKeyNotConsumed"]=![NSApp.mainMenu performKeyEquivalent:key(@"e",0,14)];ImGui::GetIO().WantTextInput=text;
  perform("Rotate");
  NSRect frame=window.frame;[window setContentSize:NSMakeSize(860,600)];proof["narrowToolbar"]=window.toolbar.items.count>=7;[window setFrame:frame display:YES];
  editor->command({{"op","seek"},{"frame",142}});
  [window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
  if(std::getenv("STUDIO_CHROME_FULLSCREEN")){
    [window toggleFullScreen:nil];std::string output=path;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC),dispatch_get_main_queue(),^{
      studio::Json state;state["fullScreen"]=bool(window.styleMask&NSWindowStyleMaskFullScreen);state["toolbarPresent"]=window.toolbar.items.count>=7;std::ofstream f(output+".fullscreen");f<<state.dump(2);[window toggleFullScreen:nil];
    });
  }
  std::ofstream file(path);file<<proof.dump(2);
}

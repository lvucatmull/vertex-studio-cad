// Opt-in integration probe. Uses real menu targets and the real ImGui input queue.
// The test runner launches only one app, with an isolated preferences suite/recovery.
static void start_workspace_probe(NSWindow *main_window){
  const char *test=std::getenv("STUDIO_WORKSPACE_TEST"),*restore=std::getenv("STUDIO_WORKSPACE_RESTORE");
  if(!test&&!restore)return;
  std::string directory=test?test:restore;std::filesystem::create_directories(directory);
  static int step=0;static studio::Json proof,baseline;static size_t undo_count;
  bool restoring=restore!=nullptr;
  auto perform=[](const char *label){for(NSMenuItem *group in NSApp.mainMenu.itemArray)for(NSMenuItem *item in group.submenu.itemArray)if([item.title isEqualToString:@(label)]&&[studio_chrome validateMenuItem:item]){[item.menu performActionForItemAtIndex:[item.menu indexOfItem:item]];return true;}return false;};
  auto mouse=[](int id,const char *name,bool down){
    auto context=main_context;studio::Json widgets=editor->widgets;
    if(id>=0){NSWindow *w=panel_windows[@(id)];if(!w)return false;context=((StudioPanelController*)w.contentViewController).context;widgets=editor->surface_widgets[id];}
    if(!widgets.contains(name))return false;auto r=widgets.at(name);ImGui::SetCurrentContext(context);auto &io=ImGui::GetIO();io.AddFocusEvent(true);io.AddMousePosEvent(r[0].get<float>()+std::min(25.f,r[2].get<float>()/2),r[1].get<float>()+r[3].get<float>()/2);io.AddMouseButtonEvent(0,down);ImGui::SetCurrentContext(main_context);return true;
  };
  [NSTimer scheduledTimerWithTimeInterval:.4 repeats:YES block:^(NSTimer *timer){
    ImGui::SetCurrentContext(main_context);
    if(restoring){
      if(step==0){proof["restoredTheme"]=editor->appearance==1&&editor->accent==1&&std::abs(editor->ui_scale-1.1f)<.001f&&std::abs(editor->font_scale-1.1f)<.001f;proof["restoredOSWindow"]=panel_windows[@(studio::Editor::Render)]!=nil;proof["restoredLayout"]=editor->render_open&&editor->placements[studio::Editor::Render].detached&&editor->preferences_open;capture_path=directory+"/native-restored.png";}
      if(step==1)proof["restoreDefaultsClick"]=mouse(-1,"Restore defaults",true);
      if(step==2)mouse(-1,"Restore defaults",false);
      if(step==4){proof["defaultsApplied"]=editor->appearance==0&&editor->accent==0&&editor->ui_scale==1&&editor->font_scale==1;proof["layoutReset"]=panel_windows.count==0&&!editor->render_open;write_text(directory+"/native-restore-proof.json",proof.dump(2));[timer invalidate];[NSApp terminate:nil];}
      step++;return;
    }
    switch(step){
      case 0: editor->reset_workspace();editor->command({{"op","poseValue"},{"joint",1},{"channel",0},{"value",.42}});baseline=engine.document.history_state();undo_count=engine.document.past.size();proof["menuOpen"]=perform("Render Settings");break;
      case 1:{auto *window=ImGui::FindWindowByName("Render Settings");proof["rightDock"]=window&&std::abs(window->Pos.x+window->Size.x-main_window.contentView.bounds.size.width)<2;capture_path=directory+"/native-docked.png";break;}
      case 2:proof["detachClick"]=mouse(-1,"Render Settings placement",true);break;
      case 3:mouse(-1,"Render Settings placement",false);break;
      case 4:{NSWindow *w=panel_windows[@(studio::Editor::Render)];proof["independentOSWindow"]=w&&w!=main_window&&w.windowNumber!=main_window.windowNumber&&w.styleMask&NSWindowStyleMaskTitled;proof["sharedDraftAfterDetach"]=engine.document.history_state()==baseline;if(w)((StudioPanelController*)w.contentViewController).capture=@((directory+"/native-detached.png").c_str());break;}
      case 5:proof["detachedEditClick"]=mouse(studio::Editor::Render,"Render Wireframe",true);break;
      case 6:mouse(studio::Editor::Render,"Render Wireframe",false);break;
      case 7:proof["detachedEditsSharedDocument"]=engine.document.rendering["mode"]=="Wireframe"&&engine.document.past.size()==undo_count+1;proof["dockRightClick"]=mouse(studio::Editor::Render,"Render Settings placement",true);break;
      case 8:mouse(studio::Editor::Render,"Render Settings placement",false);break;
      case 9:proof["redockedOSWindowClosed"]=panel_windows.count==0&&!editor->placements[studio::Editor::Render].detached;proof["closeClick"]=mouse(-1,"Render Settings close",true);break;
      case 10:mouse(-1,"Render Settings close",false);break;
      case 11:proof["closed"]=!editor->render_open;perform("Render Settings");break;
      case 12:{proof["reopened"]=editor->render_open;proof["draftPreserved"]=engine.document.draft.size()==1&&std::abs(engine.document.draft.begin()->second-.42f)<.0001;editor->command({{"op","panel"},{"id",studio::Editor::Render},{"action","detach"}});proof["appSettingsMenu"]=perform("Settings...");auto p=editor->workspace_preferences();p["theme"]=1;p["accent"]=1;p["uiScale"]=1.1;p["fontScale"]=1.1;editor->command({{"op","preferences"},{"data",p}});break;}
      case 14:{NSWindow *w=panel_windows[@(studio::Editor::Render)];proof["detachedAppearance"]=w&&[w.appearance.name isEqualToString:NSAppearanceNameAqua];proof["unifiedToolbarPreserved"]=main_window.toolbarStyle==NSWindowToolbarStyleUnifiedCompact&&main_window.toolbar.items.count>=7;proof["savedPreferences"]=editor->workspace_preferences();capture_path=directory+"/native-settings-light.png";if(w)((StudioPanelController*)w.contentViewController).capture=@((directory+"/native-detached-light.png").c_str());break;}
      case 15:{NSWindow *w=panel_windows[@(studio::Editor::Render)];if(w)[w performClose:nil];break;}
      case 16:proof["osClose"]=!editor->render_open;perform("Render Settings");break;
      case 17:{proof["osReopenDetached"]=panel_windows[@(studio::Editor::Render)]!=nil&&editor->placements[studio::Editor::Render].detached;NSEvent *key=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagCommand timestamp:0 windowNumber:main_window.windowNumber context:nil characters:@"," charactersIgnoringModifiers:@"," isARepeat:NO keyCode:43];proof["commandComma"]=bool([NSApp.mainMenu performKeyEquivalent:key]);break;}
      case 18:perform("Texture Assets");break;
      case 19:proof["textureDetachClick"]=mouse(-1,"Texture Assets placement",true);break;
      case 20:mouse(-1,"Texture Assets placement",false);break;
      case 21:{NSWindow *w=panel_windows[@(studio::Editor::Textures)];proof["textureOSWindow"]=w!=nil;if(w)((StudioPanelController*)w.contentViewController).capture=@((directory+"/native-texture-detached.png").c_str());break;}
      case 22:proof["textureDockClick"]=mouse(studio::Editor::Textures,"Texture Assets placement",true);break;
      case 23:mouse(studio::Editor::Textures,"Texture Assets placement",false);break;
      case 24:proof["textureRedock"]=panel_windows[@(studio::Editor::Textures)]==nil&&editor->textures_open;capture_path=directory+"/native-texture-redocked.png";break;
      case 25:editor->command({{"op","panel"},{"id",studio::Editor::Textures},{"action","close"}});editor->open_feature(studio::Editor::Preferences);break;
      case 26:write_text(directory+"/native-proof.json",proof.dump(2));write_text(directory+"/native-final-state.json",editor->state().dump(2));[timer invalidate];[NSApp terminate:nil];break;
    }
    step++;
  }];
}

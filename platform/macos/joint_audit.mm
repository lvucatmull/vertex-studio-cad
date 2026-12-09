// Opt-in, isolated UI audit: uses the shared editor and real ImGui input queue.
static void start_joint_audit(NSWindow *window){
  if(const char *resume=std::getenv("STUDIO_RESUME_SESSION")){
    auto s=studio::Json::parse(read_text(resume));editor->load_project(s);
    auto &d=engine.document;
    for(size_t j=0;j<d.joints.size();j++)for(int c=0;c<9;c++){float v=s.at("evaluated")[j][c];if(std::abs(v-d.posed(j,c))>1e-5f)d.draft[{int(j),c}]=v;}
    d.evaluate_scene();editor->asset.pose(d);engine.selected=s.value("selected",0);editor->load_preferences(s.at("preferences"));
    editor->tool=s.value("tool",std::string("Rotate"))=="Move"?0:1;editor->select_only=s.value("tool",std::string())=="Select";
    editor->selected_camera=s.value("selectedCamera",-1);editor->view_camera=s.value("viewCamera",-1);editor->resolution_gate=s.value("resolutionGate",true);
    editor->axis_space=s.value("axisSpace",0);editor->move_snap=s.value("moveSnap",false);editor->rotate_snap=s.value("rotateSnap",false);editor->handle_scale=s.value("handleScale",1.f);
    editor->selected_channels=s.at("selectedChannels").get<std::array<bool,9>>();engine.playback_range=s.at("playbackRange").get<std::array<int,2>>();
    editor->status="Restored protected shot and unrecorded pose after verification";
    write_text(std::string(resume)+".restored.json",editor->state().dump(2));
  }
  const char *target=std::getenv("STUDIO_JOINT_AUDIT");if(!target)return;
  std::string directory=target;std::filesystem::create_directories(directory);
  static int step=0;static studio::Json proof,initial,created;
  auto mouse=[](const char *name,bool down){if(!editor->widgets.contains(name))return false;auto r=editor->widgets.at(name);auto &io=ImGui::GetIO();io.AddFocusEvent(true);io.AddMousePosEvent(r[0].get<float>()+20,r[1].get<float>()+r[3].get<float>()/2);io.AddMouseButtonEvent(0,down);return true;};
  [NSTimer scheduledTimerWithTimeInterval:.5 repeats:YES block:^(NSTimer *timer){
    ImGui::SetCurrentContext(main_context);auto &io=ImGui::GetIO();auto &d=engine.document;
    switch(step){
      case 0:{editor->reset_workspace();initial=d.save();bool found=false;auto cs=editor->menu_commands();for(auto &c:cs)if(c.menu=="Create"&&c.label=="Joint..."){c.run();found=true;}proof["createMenu"]=found;editor->joint_parent=-1;editor->joint_position={1,2,0};editor->joint_chain=true;break;}
      case 1:capture_path=directory+"/03-native-create-preview.png";break;
      case 2:proof["createPointer"]=mouse("Create at position",true);break;
      case 3:mouse("Create at position",false);break;
      case 4:{proof["rootCreatedSelected"]=d.joints.size()==initial["joints"].size()+1&&engine.selected==int(d.joints.size())-1&&d.joints.back().parent==-1;proof["chainParent"]=editor->joint_parent==engine.selected;created=d.save();capture_path=directory+"/04-native-created.png";editor->joint_position={2,3,0};break;}
      case 5:mouse("Create at position",true);break;
      case 6:mouse("Create at position",false);break;
      case 7:{proof["childCreated"]=d.joints.size()==initial["joints"].size()+2&&d.joints.back().parent==int(d.joints.size())-2;io.AddKeyEvent(ImGuiKey_Escape,true);break;}
      case 8:io.AddKeyEvent(ImGuiKey_Escape,false);proof["escapeFinishes"]=!editor->joint_create_mode;break;
      case 9:{auto b=d.save();editor->command({{"op","jointPosition"},{"joint",engine.selected},{"position",{3,4,1}},{"world",true}});auto a=d.save();proof["restEdit"]=a!=b;editor->command({{"op","undo"}});proof["undoRest"]=d.save()==b;editor->command({{"op","redo"}});proof["redoRest"]=d.save()==a;write_text(directory+"/joint.animation.json",a.dump(2));editor->load_project(studio::Json::parse(read_text(directory+"/joint.animation.json")));proof["reopen"]=d.save()==a;engine.selected=int(d.joints.size())-1;capture_path=directory+"/05-native-rest-edited.png";break;}
      case 10:proof["restFieldPointer"]=mouse("Rest position",true);break;
      case 11:mouse("Rest position",false);io.AddKeyEvent(ImGuiMod_Super,true);io.AddKeyEvent(ImGuiKey_A,true);break;
      case 12:io.AddKeyEvent(ImGuiKey_A,false);io.AddKeyEvent(ImGuiMod_Super,false);io.AddInputCharactersUTF8("4.5");break;
      case 13:io.AddKeyEvent(ImGuiKey_Enter,true);break;
      case 14:io.AddKeyEvent(ImGuiKey_Enter,false);proof["numericRestKeyboard"]=std::abs(d.rest_world().back()[12]-4.5f)<1e-4;capture_path=directory+"/05b-native-numeric-keyboard.png";break;
      case 15:{auto b=d.save();editor->command({{"op","poseValue"},{"joint",engine.selected},{"channel",0},{"value",.25}});proof["poseSeparate"]=d.save()==b&&d.draft.size()==1;editor->command({{"op","jointPosition"},{"joint",engine.selected},{"position",{0,0,0}}});proof["draftProtected"]=d.save()==b&&editor->status.find("Record or revert")!=std::string::npos;editor->command({{"op","seek"},{"frame",d.frame}});editor->command({{"op","panel"},{"id",1},{"action","detach"}});break;}
      case 16:{NSWindow *w=panel_windows[@1];proof["independentJointWindow"]=w&&w!=window;if(w)((StudioPanelController*)w.contentViewController).capture=@((directory+"/06-native-joint-detached.png").c_str());break;}
      case 17:editor->command({{"op","panel"},{"id",1},{"action","dock"}});editor->command({{"op","key"},{"joint",engine.selected},{"channel",0}});editor->command({{"op","seek"},{"frame",24}});editor->command({{"op","value"},{"joint",engine.selected},{"channel",0},{"value",.5}});editor->command({{"op","seek"},{"frame",1}});break;
      default:{
        int phase=step-18;
        if(phase<27){int theme=phase/9,id=phase%9;editor->appearance=theme;editor->accent=theme;if(id==5&&d.cameras.empty()){for(auto &c:editor->menu_commands())if(c.menu=="Create/Cameras"&&c.label=="Camera")c.run();}editor->open_feature(id);capture_path=directory+"/design-"+std::to_string(theme)+"-"+std::to_string(id)+".png";}
        else if(phase==27){editor->appearance=1;editor->ui_scale=1.2;editor->font_scale=1.2;editor->open_feature(studio::Editor::Preferences);[window setContentSize:NSMakeSize(1000,760)];}
        else if(phase==28)capture_path=directory+"/07-native-light-scaled-narrow.png";
        else if(phase==29){proof["jointCountPreservedAcrossPanels"]=d.joints.size()==initial["joints"].size()+2;proof["nativeChrome"]=editor->native_chrome&&window.toolbar!=nil;write_text(directory+"/native-proof.json",proof.dump(2));write_text(directory+"/native-final-state.json",editor->state().dump(2));[timer invalidate];[NSApp terminate:nil];}
      }
    }step++;
  }];
}

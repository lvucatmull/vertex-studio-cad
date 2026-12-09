#include "editor.hpp"
namespace studio {
std::vector<Editor::MenuCommand> Editor::menu_commands(){
  auto &d=engine.document; bool idle=edit_available();
  std::vector<MenuCommand> result;
  auto add=[&](const char*m,const char*l,const char*k,bool enabled,auto action,bool selected=false){result.push_back({m,l,k,enabled,selected,action});};
  add("File","New shot","n",idle,[this]{new_shot(model_choice==2?"lamp-stage-rigged":model_choice?"portfolio-human-rigged":"industrial-robot-arm-rigged");});
  add("File","Open project...","o",idle&&bool(open_file),[this]{open_file();});
  add("File","Import...","i",idle&&bool(import_model_file),[this]{import_model_file();});
  add("File","Import Options...","",idle,[this]{open_feature(Import);});
  add("File","Save project","s",idle&&bool(save_file),[this]{save_file(engine.document.save().dump(2));});
  add("File","Restore recovery","",idle&&bool(restore_recovery),[this]{restore_recovery();});
  add("File/Export Scene","GLB...","",idle&&bool(export_scene_glb),[this]{export_scene_glb();});
  add("File","Export video...","",idle&&bool(export_video),[this]{export_video();});
  add("Create/Cameras","Camera","",idle,[this]{command({{"op","createCamera"}});selected_camera=int(engine.document.cameras.size())-1;open_feature(Camera);});
  add("Create","Joint...","",idle,[this]{joint_create_mode=true;joint_parent=engine.selected;playing=false;open_feature(Rig);});
  add("Create","Lamp stage shot","",idle,[this]{lamp();});
  add("Panels","Look Through Selected","",selected_camera>=0&&selected_camera<int(d.cameras.size()),[this]{view_camera=selected_camera;});
  add("Panels","Perspective editor","",true,[this]{view_camera=-1;},view_camera==-1);
  add("Panels","Camera Attributes","",selected_camera>=0,[this]{open_feature(Camera);});
  add("Panels","Resolution Gate 16:9","",true,[this]{resolution_gate=!resolution_gate;},resolution_gate);
  add("Edit","Undo","z",idle&&!d.past.empty(),[this]{command({{"op","undo"}});});
  add("Edit","Redo","Z",idle&&!d.future.empty(),[this]{command({{"op","redo"}});});
  const char* names[]={"Select","Move","Rotate","Scale"};const char* keys[]={"q","w","e","r"};
  for(int t=0;t<4;t++)add("Edit",names[t],keys[t],idle,[this,t]{set_tool(t-1);},t==0?select_only:!select_only&&tool==t-1);
  add("Modeling","Modeling Toolkit","",true,[this]{open_feature(Modeling);});
  add("Rigging","Rig / Constraints / Layers","",true,[this]{open_feature(Rig);});
  add("Rigging","Create Joint...","",idle,[this]{joint_create_mode=true;joint_parent=engine.selected;playing=false;open_feature(Rig);});
  add("Rigging","Show rig","",true,[this]{show_rig=!show_rig;},show_rig);
  add("Animation",playing?"Pause":"Play"," ",idle,[this]{playing=!playing;},playing);
  add("Animation","Set pose key","",idle,[this]{command({{"op","poseKey"}});});
  add("Animation","Shot Review","",true,[this]{open_feature(Review);});
  add("Animation","Graph Editor","",true,[this]{panel_visible[4]=true;graph=true;});
  add("Examples","Wave example","",idle,[this]{wave();});
  add("Rendering","Render Settings","",true,[this]{open_feature(Render);});
  add("Rendering","Texture Assets","",true,[this]{open_feature(Textures);});
  add("Rendering","Lights","",true,[this]{open_feature(Lights);});
  const char* panels[]={"Tool Box","Outliner","Channel Box","Tool Settings","Timeline"};
  for(int n=0;n<5;n++)add("Window",panels[n],"",true,[this,n]{panel_visible[n]=!panel_visible[n];},panel_visible[n]);
  for(auto pair:std::vector<std::pair<const char*,bool*>>{{"Modeling Toolkit",&modeling_open},{"Rig / Layers",&controls_open},{"Render Settings",&render_open},{"Texture Assets",&textures_open},{"Lights",&lights_open}}){auto flag=pair.second;add("Window",pair.first,"",true,[flag]{*flag=!*flag;},*flag);}
  add("Window","Restore workspace","",idle,[this]{reset_workspace();panel_visible.fill(true);if(native_chrome)panel_visible[0]=false;});
  add("Window","Settings...",",",true,[this]{open_feature(Preferences);});
  for(auto &c:result)c.enabled=c.enabled&&!input_locked;
  return result;
}
void Editor::menu_bar(){
  if(native_chrome||!ImGui::BeginMainMenuBar())return;
  auto commands=menu_commands();
  for(auto name:{"File","Create","Panels","Edit","Modeling","Rigging","Animation","Examples","Rendering","Window"}){
    bool open=ImGui::BeginMenu(name);remember((std::string("Menu ")+name).c_str());
    if(open){
      for(auto &c:commands){
        auto slash=c.menu.find('/');auto parent=c.menu.substr(0,slash);if(parent!=name)continue;
        bool nested=slash!=std::string::npos;
        if(nested&&!ImGui::BeginMenu(c.menu.substr(slash+1).c_str())){remember(("Menu "+c.menu.substr(slash+1)).c_str());continue;}
        if(ImGui::MenuItem(c.label.c_str(),nullptr,c.selected,c.enabled))c.run();remember(("Menu "+c.label).c_str());
        if(nested)ImGui::EndMenu();
      }ImGui::EndMenu();
    }
  }ImGui::EndMainMenuBar();
}
void Editor::modeling_panel(){
  if(!feature_here(Modeling))return;
  auto &d=engine.document;
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x-390,130},ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize({370,360},ImGuiCond_FirstUseEver);
  if(begin_feature(Modeling)){
    ImGui::TextUnformatted("VERTEX COMPONENTS");
    ImGui::TextWrapped("Select a vertex in the viewport or by index. Position is in rest/model space; the rig still deforms the edited surface.");
    ImGui::BeginDisabled(vertex_editing);
    ImGui::SetNextItemWidth(180);
    ImGui::InputInt("Vertex",&vertex_selected);remember("Model vertex");
    vertex_selected=std::clamp(vertex_selected,0,std::max(0,d.vertex_count-1));
    ImGui::EndDisabled();
    if(d.vertex_count>0){
      auto delta=d.vertex_offsets.count(vertex_selected)?d.vertex_offsets.at(vertex_selected):std::array<float,3>{};
      std::array<float,3> pos{};for(int a=0;a<3;a++)pos[a]=asset.rest[vertex_selected*3+a]+delta[a];
      for(int a=0;a<3;a++){
        ImGui::PushID(a);bool changed=ImGui::DragFloat(a==0?"Position X":a==1?"Position Y":"Position Z",&pos[a],.01f,-100,100,"%.3f");remember(a==0?"Vertex X":a==1?"Vertex Y":"Vertex Z");
        if(ImGui::IsItemActivated()){command({{"op","beginEdit"}});vertex_editing=true;playing=false;}
        if(changed&&vertex_editing){for(int k=0;k<3;k++)delta[k]=pos[k]-asset.rest[vertex_selected*3+k];command({{"op","previewEdit"},{"command",{{"op","vertexOffset"},{"vertex",vertex_selected},{"offset",delta}}}});}
        if(vertex_editing&&(ImGui::IsKeyPressed(ImGuiKey_Escape)||ImGui::GetIO().AppFocusLost)){command({{"op","cancelDrag"}});vertex_editing=false;}
        else if(vertex_editing&&ImGui::IsItemDeactivated()){command({{"op","endDrag"}});vertex_editing=false;}
        ImGui::PopID();
      }
      ImGui::BeginDisabled(!edit_available()||!d.vertex_offsets.count(vertex_selected));
      if(ImGui::Button("Reset selected vertex"))command({{"op","vertexOffset"},{"vertex",vertex_selected},{"offset",{0,0,0}}});remember("Reset vertex");
      ImGui::EndDisabled();
      ImGui::Text("%d vertices | %zu edited",d.vertex_count,d.vertex_offsets.size());
      ImGui::TextWrapped("Drag = one Undo step. Esc cancels. File > Save project embeds edits. Topology and skin weights are preserved.");
    }
  }
  ImGui::End();
}
}

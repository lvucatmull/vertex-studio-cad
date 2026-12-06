#include "editor.hpp"
namespace studio {
void Editor::menu_bar(){
  auto &d=engine.document;
  auto item=[&](const char* label,const char* shortcut,bool enabled,auto action){
    if(ImGui::MenuItem(label,shortcut,false,enabled))action();
    remember((std::string("Menu ")+label).c_str());
  };
  if(!ImGui::BeginMainMenuBar())return;
  auto menu=[&](const char* name){bool open=ImGui::BeginMenu(name);remember((std::string("Menu ")+name).c_str());return open;};
  bool idle=edit_available();
  if(menu("File")){
    item("New shot",nullptr,idle,[&]{new_shot(model_choice==2?"lamp-stage-rigged":model_choice?"portfolio-human-rigged":"industrial-robot-arm-rigged");});
    item("Open project...",nullptr,idle&&bool(open_file),[&]{open_file();});
    item("Import...",nullptr,idle&&bool(import_model_file),[&]{import_model_file();});
    item("Import Options...",nullptr,idle,[&]{import_options_open=true;});
    item("Save project",nullptr,idle&&bool(save_file),[&]{save_file(d.save().dump(2));});
    item("Restore recovery",nullptr,idle&&bool(restore_recovery),[&]{restore_recovery();});
    if(ImGui::BeginMenu("Export Scene",idle)){item("GLB...",nullptr,idle&&bool(export_scene_glb),[&]{export_scene_glb();});ImGui::EndMenu();}remember("Menu Export Scene");
    item("Export video...",nullptr,idle&&bool(export_video),[&]{export_video();});
    ImGui::EndMenu();
  }
  if(menu("Create")){
    if(ImGui::BeginMenu("Cameras")){
      item("Camera",nullptr,idle,[&]{command({{"op","createCamera"}});selected_camera=int(d.cameras.size())-1;camera_open=true;});ImGui::EndMenu();
    }remember("Menu Cameras");
    item("Lamp stage shot",nullptr,idle,[&]{lamp();});
    ImGui::EndMenu();
  }
  if(menu("Panels")){
    item("Look Through Selected",nullptr,selected_camera>=0&&selected_camera<int(d.cameras.size()),[&]{view_camera=selected_camera;});
    item("Perspective editor",nullptr,true,[&]{view_camera=-1;});
    item("Camera Attributes",nullptr,selected_camera>=0,[&]{camera_open=true;});
    ImGui::MenuItem("Resolution Gate 16:9",nullptr,&resolution_gate);remember("Menu Resolution Gate 16:9");
    ImGui::EndMenu();
  }
  if(menu("Edit")){
    item("Undo","Cmd/Ctrl+Z",idle&&!d.past.empty(),[&]{command({{"op","undo"}});});
    item("Redo","Cmd/Ctrl+Shift+Z",idle&&!d.future.empty(),[&]{command({{"op","redo"}});});
    ImGui::Separator();
    const char* names[]={"Select","Move","Rotate","Scale"};const char* keys[]={"Q","W","E","R"};
    for(int t=0;t<4;t++)item(names[t],keys[t],idle,[&,t]{set_tool(t-1);});
    ImGui::EndMenu();
  }
  if(menu("Modeling")){
    item("Modeling Toolkit",nullptr,true,[&]{modeling_open=true;});
    ImGui::EndMenu();
  }
  if(menu("Rigging")){
    item("Rig / Constraints / Layers",nullptr,true,[&]{controls_open=true;});
    if(ImGui::MenuItem("Show rig",nullptr,&show_rig)){}remember("Menu Show rig");
    ImGui::EndMenu();
  }
  if(menu("Animation")){
    item(playing?"Pause":"Play","Space",idle,[&]{playing=!playing;});
    item("Set pose key",nullptr,idle,[&]{command({{"op","poseKey"}});});
    item("Shot Review",nullptr,true,[&]{review_open=true;});
    item("Graph Editor",nullptr,true,[&]{panel_visible[4]=true;graph=true;});
    ImGui::EndMenu();
  }
  if(menu("Examples")){
    item("Wave example",nullptr,idle,[&]{wave();});
    ImGui::EndMenu();
  }
  if(menu("Rendering")){
    item("Render Settings",nullptr,true,[&]{render_open=true;});
    item("Texture Assets",nullptr,true,[&]{textures_open=true;});
    item("Lights",nullptr,true,[&]{lights_open=true;});
    ImGui::EndMenu();
  }
  if(menu("Window")){
    const char* names[]={"Tool Box","Outliner","Channel Box","Tool Settings","Timeline"};
    for(int n=0;n<5;n++){ImGui::MenuItem(names[n],nullptr,&panel_visible[n]);remember((std::string("Menu ")+names[n]).c_str());}
    ImGui::MenuItem("Modeling Toolkit",nullptr,&modeling_open);remember("Menu Window Modeling Toolkit");
    ImGui::MenuItem("Rig / Layers",nullptr,&controls_open);
    ImGui::MenuItem("Render Settings",nullptr,&render_open);
    ImGui::MenuItem("Texture Assets",nullptr,&textures_open);
    ImGui::MenuItem("Lights",nullptr,&lights_open);
    ImGui::Separator();item("Restore workspace",nullptr,true,[&]{if(engine.drag_base)command({{"op","cancelDrag"}});vertex_editing=false;panel_visible.fill(true);modeling_open=controls_open=render_open=textures_open=lights_open=false;graph=false;});
    ImGui::EndMenu();
  }
  ImGui::EndMainMenuBar();
}
void Editor::modeling_panel(){
  auto &d=engine.document;
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x-390,130},ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize({370,360},ImGuiCond_FirstUseEver);
  if(ImGui::Begin("Modeling Toolkit",&modeling_open)){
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

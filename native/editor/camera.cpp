#include "editor.hpp"
namespace studio {
void Editor::lamp(){
  new_shot("lamp-stage-rigged");command({{"op","lampAction"}});engine.playback_range={1,288};
  command({{"op","createCamera"},{"name","Lamp master"},{"pose",{0,3,23,-2.5,0,0,35}}});
  command({{"op","cameraKey"},{"camera",0}});
  command({{"op","seek"},{"frame",288}});
  for(auto [c,v]:std::vector<std::pair<int,float>>{{0,.35f},{1,3.15f},{2,22.5f},{6,36.f}})command({{"op","cameraValue"},{"camera",0},{"channel",c},{"value",v}});
  command({{"op","cameraKey"},{"camera",0}});command({{"op","renderCamera"},{"camera",0}});
  command({{"op","seek"},{"frame",1}});selected_camera=view_camera=0;camera_open=true;
}
void Editor::camera_panel(){
  if(!feature_here(Camera))return;
  auto &d=engine.document;
  if(selected_camera<0||selected_camera>=int(d.cameras.size())){selected_camera=-1;if(camera_open){if(begin_feature(Camera))ImGui::TextWrapped("Select a camera in the Outliner or create one with Create > Cameras.");ImGui::End();}return;}
  if(!camera_open)return;
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x-380,130},ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize({360,590},ImGuiCond_FirstUseEver);
  if(begin_feature(Camera)){
    ImGui::TextUnformatted(d.cameras[selected_camera].name.c_str());

    // Live channel edits use the shared undo transaction.
    const char* labels[]={"Camera X","Camera Y","Camera Z","Camera Rotate X","Camera Rotate Y","Camera Rotate Z","Focal length mm"};
    ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputScalar,true);
    for(int c=0;c<7;c++){
      float v=camera_pose(d.cameras[selected_camera],d.frame)[c];
      bool changed=ImGui::DragFloat(labels[c],&v,c<3?.03f:.1f,c==6?10.f:-1000.f,c==6?300.f:1000.f,"%.3f");remember(labels[c]);
      if(ImGui::IsItemActivated()){command({{"op","beginEdit"}});camera_editing=true;playing=false;}
      if(changed&&camera_editing)command({{"op","previewEdit"},{"command",{{"op","cameraValue"},{"camera",selected_camera},{"channel",c},{"value",v}}}});
      if(camera_editing&&(ImGui::IsKeyPressed(ImGuiKey_Escape)||ImGui::GetIO().AppFocusLost)){command({{"op","cancelDrag"}});camera_editing=false;}
      else if(camera_editing&&ImGui::IsItemDeactivated()){command({{"op","endDrag"}});camera_editing=false;}
    }
    ImGui::PopItemFlag();
    if(ImGui::Button("Set camera key"))command({{"op","cameraKey"},{"camera",selected_camera}});remember("Set camera key");
    if(ImGui::Button("Use as render camera"))command({{"op","renderCamera"},{"camera",selected_camera}});remember("Use as render camera");
    ImGui::Checkbox("Resolution Gate 16:9",&resolution_gate);remember("Resolution Gate");
    ImGui::Text("Render: %s",d.render_camera<0?"Legacy orbit":d.cameras[d.render_camera].name.c_str());
    ImGui::Text("Frame %.1f | %zu pose keys",d.frame,d.cameras[selected_camera].channels[0].keys.size());
    ImGui::TextWrapped("36 mm horizontal film aperture. Smooth keys interpolate XYZ, Euler degrees and lens. Animated value edits record a key at the current frame.");
    if(d.model=="lamp-stage-rigged"){
      ImGui::InputInt("Approach end",&lamp_approach);remember("Approach end");
      ImGui::InputInt("Leap apex",&lamp_apex);remember("Leap apex");
      ImGui::InputInt("I landing",&lamp_landing);remember("I landing");
      ImGui::TextWrapped("Rebuild replaces rig keys; camera keys are preserved. Undo restores the previous blocking.");
      if(ImGui::Button("Rebuild editable blocking"))command({{"op","lampAction"},{"approach",lamp_approach},{"apex",lamp_apex},{"landing",lamp_landing}});remember("Rebuild editable blocking");
    }
  }ImGui::End();
}
}

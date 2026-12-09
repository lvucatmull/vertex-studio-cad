#include "editor.hpp"
#include <algorithm>
namespace studio {
void Editor::create_joint(){
  if(command({{"op","jointCreate"},{"name",joint_name},{"parent",joint_parent},{"position",joint_position},{"world",joint_world}})){
    selected_camera=-1;show_rig=true;
    if(joint_chain)joint_parent=engine.selected;else joint_create_mode=false;
    status="Joint created. Rest position: Rig panel. Animated pose: Channel Box / Move.";
  }
}
void Editor::joint_panel(){
  auto &d=engine.document;
  ImGui::SeparatorText("Joint / Rest position");
  if(ImGui::Button(joint_create_mode?"Finish creating (Esc)":"Create Joint...")){joint_create_mode=!joint_create_mode;if(joint_create_mode){joint_parent=engine.selected;playing=false;}}remember("Create Joint");
  if(joint_create_mode){
    ImGui::TextWrapped("CREATING JOINT | Click the viewport for an XY preview at its current depth, or enter XYZ. Confirm with Create; Esc finishes without adding.");
    ImGui::TextWrapped("Preview follows the parent pose. XYZ fields describe rest coordinates.");
    ImGui::InputText("Name",joint_name,sizeof(joint_name));remember("Joint name");
    joint_parent=std::clamp(joint_parent,-1,int(d.joints.size())-1);
    if(ImGui::BeginCombo("Parent",joint_parent<0?"Root (no parent)":d.joints[joint_parent].name.c_str())){
      if(ImGui::Selectable("Root (no parent)",joint_parent<0))joint_parent=-1;
      for(int j=0;j<int(d.joints.size());j++)if(ImGui::Selectable(d.joints[j].name.c_str(),joint_parent==j))joint_parent=j;
      ImGui::EndCombo();
    }remember("Joint parent");
    ImGui::Checkbox("World rest coordinates",&joint_world);remember("Joint space");
    ImGui::InputFloat3("Position XYZ",joint_position.data(),"%.3f");remember("Joint position");
    ImGui::Checkbox("Continue as child chain",&joint_chain);remember("Joint chain");
    ImGui::BeginDisabled(!edit_available()||!d.draft.empty());
    if(ImGui::Button("Create at position"))create_joint();remember("Create at position");
    ImGui::EndDisabled();
    if(!d.draft.empty())ImGui::TextWrapped("Record or revert unrecorded pose in Channel Box first.");
  }
  if(joint_create_mode&&!ImGui::GetIO().WantTextInput&&ImGui::IsKeyPressed(ImGuiKey_Escape))joint_create_mode=false;
  int j=std::clamp(engine.selected,0,int(d.joints.size())-1);
  ImGui::SeparatorText("Selected Joint / Rest");
  ImGui::TextWrapped("Selected: %s",d.joints[j].name.c_str());
  ImGui::TextWrapped("Rest edits move the child subtree. Keys and skin weights stay intact; existing animation can change around the new pivot. New joints are unweighted.");
  auto rests=d.rest_world();
  ImGui::Checkbox("World rest coordinates##edit",&joint_world);remember("Rest space");
  auto p=joint_world?point(rests[j],{0,0,0}):point(d.joints[j].bind,{0,0,0});
  ImGui::TextUnformatted("Rest position  X / Y / Z");
  ImGui::BeginDisabled(!edit_available()||!d.draft.empty());
  ImGui::SetNextItemWidth(-1);
  if(ImGui::InputFloat3("##Rest XYZ",p.data(),"%.3f",ImGuiInputTextFlags_EnterReturnsTrue))command({{"op","jointPosition"},{"joint",j},{"position",p},{"world",joint_world}});remember("Rest position");
  ImGui::EndDisabled();
  if(!d.draft.empty())ImGui::TextWrapped("Rest editing paused: record or revert unrecorded pose in Channel Box.");
  ImGui::TextWrapped("Rest X / Y / Z: type then Enter to apply (one Undo). To animate, select the joint, press W and drag an axis or edit TX / TY / TZ in Channel Box, then Set pose key.");
  ImGui::Separator();
}
}

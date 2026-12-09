#include "editor.hpp"
#include <algorithm>
namespace studio {
void Editor::character_panel(){
  if(!feature_here(Rig))return;
  ImGui::SetNextWindowSize({540,650},ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos({340,100},ImGuiCond_FirstUseEver);
  if(!begin_feature(Rig)){ImGui::End();return;}
  auto &d=engine.document;
  joint_panel();
  bool show_rules=ImGui::CollapsingHeader("Local channel locks / rotation limits");remember("Local channel rules");
  if(show_rules){
  int selected=std::clamp(engine.selected,0,int(d.joints.size())-1);
  if(ImGui::BeginCombo("Joint",d.joints[selected].name.c_str())){for(int j=0;j<int(d.joints.size());j++)if(ImGui::Selectable(d.joints[j].name.c_str(),j==selected))command({{"op","select"},{"joint",j}});ImGui::EndCombo();}remember("Rule joint");
  for(int c=0;c<6;c++){
    ImGui::PushID(3000+c);auto r=d.joints[selected].localRules[c];
    ImGui::Text("%s %c: %.3f%s",c<3?"Translate":"Rotate","XYZ"[c%3],d.posed(selected,c),r.locked?" [LOCKED]":"");
    bool locked=r.locked;if(ImGui::Checkbox("Lock",&locked))command({{"op","localRule"},{"joint",selected},{"channel",c},{"locked",locked}});remember(("Rule lock "+std::to_string(c)).c_str());
    if(c>=3){
      ImGui::SameLine();bool lo=r.minEnabled;if(ImGui::Checkbox("Min",&lo))command({{"op","localRule"},{"joint",selected},{"channel",c},{"minEnabled",lo}});remember(("Rule min enabled "+std::to_string(c)).c_str());
      ImGui::SameLine();bool hi=r.maxEnabled;if(ImGui::Checkbox("Max",&hi))command({{"op","localRule"},{"joint",selected},{"channel",c},{"maxEnabled",hi}});remember(("Rule max enabled "+std::to_string(c)).c_str());
      float minimum=r.minimum,maximum=r.maximum;ImGui::SetNextItemWidth(140);
      if(ImGui::InputFloat("Minimum degrees",&minimum,0,0,"%.2f",ImGuiInputTextFlags_EnterReturnsTrue))command({{"op","localRule"},{"joint",selected},{"channel",c},{"minimum",minimum}});remember(("Rule minimum "+std::to_string(c)).c_str());
      ImGui::SetNextItemWidth(140);if(ImGui::InputFloat("Maximum degrees",&maximum,0,0,"%.2f",ImGuiInputTextFlags_EnterReturnsTrue))command({{"op","localRule"},{"joint",selected},{"channel",c},{"maximum",maximum}});remember(("Rule maximum "+std::to_string(c)).c_str());
      float value=d.posed(selected,c);if((r.minEnabled&&value<=r.minimum)||(r.maxEnabled&&value>=r.maximum))ImGui::TextDisabled("At rotation boundary");
    }
    ImGui::PopID();
  }
  ImGui::TextWrapped("Locks hold the local channel at its captured value. Bounds clamp composed rotation in degrees. Authored curves remain intact; limits also win over IK and constraints.");
  }
  ImGui::TextWrapped("Select a hand or foot in the Outliner. Targets and pole vectors use world coordinates. FK preserves the authored channels.");
  if(ImGui::Button("Create two-bone IK"))command({{"op","ikCreate"},{"tip",engine.selected}});
  remember("Create two-bone IK");
  for(int i=0;i<int(d.ik.size());i++){
    ImGui::PushID(i);auto h=d.ik_pose(i);int tip=h.at("tip");ImGui::Text("%s",d.joints[tip].name.c_str());
    bool enabled=h.value("enabled",true);if(ImGui::Checkbox("IK enabled / FK",&enabled))command({{"op","ikSet"},{"index",i},{"enabled",enabled}});remember(("IK enabled "+std::to_string(i)).c_str());
    ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputScalar,true);
    for(auto field:{"target","pole"}){auto v=h[field].get<std::array<float,3>>();if(ImGui::InputFloat3(field,v.data(),"%.3f"))command({{"op","ikSet"},{"index",i},{field,v}});remember((std::string(field)+" "+std::to_string(i)).c_str());}
    ImGui::PopItemFlag();
    if(ImGui::Button("Record IK key"))command({{"op","ikKey"},{"index",i}});remember(("Record IK key "+std::to_string(i)).c_str());
    ImGui::PopID();
  }
  ImGui::SeparatorText("Position / orientation constraints");
  constraint_source=std::clamp(constraint_source,0,int(d.joints.size())-1);
  if(ImGui::BeginCombo("Source",d.joints[constraint_source].name.c_str())){for(int i=0;i<int(d.joints.size());i++)if(ImGui::Selectable(d.joints[i].name.c_str(),i==constraint_source))constraint_source=i;ImGui::EndCombo();}remember("Constraint source");
  ImGui::Combo("Constraint type",&constraint_type,"Point\0Orient\0");remember("Constraint type");
  ImGui::Checkbox("Maintain offset",&constraint_offset);remember("Maintain offset");
  if(ImGui::Button("Constrain selected"))command({{"op","constraintCreate"},{"source",constraint_source},{"joint",engine.selected},{"type",constraint_type?"orient":"point"},{"maintainOffset",constraint_offset}});remember("Constrain selected");
  for(int i=0;i<int(d.constraints.size());i++){auto c=d.constraints[i];ImGui::PushID(1000+i);ImGui::Text("%s -> %s (%s)",d.joints[c["source"].get<int>()].name.c_str(),d.joints[c["joint"].get<int>()].name.c_str(),c["type"].get<std::string>().c_str());ImGui::SameLine();if(ImGui::SmallButton("Remove")){command({{"op","constraintRemove"},{"index",i}});ImGui::PopID();break;}auto offset=d.constraint_offset(i);ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputScalar,true);if(ImGui::InputFloat3(c["type"]=="point"?"Position offset":"Rotation offset",offset.data(),"%.3f"))command({{"op","constraintOffset"},{"index",i},{"value",offset}});remember(("Constraint offset "+std::to_string(i)).c_str());ImGui::PopItemFlag();ImGui::PopID();}
  ImGui::SeparatorText("Animation layers");
  if(ImGui::Button("New additive layer"))command({{"op","layerCreate"}});remember("New additive layer");ImGui::SameLine();
  if(ImGui::Button("New override layer"))command({{"op","layerCreate"},{"mode","override"}});remember("New override layer");
  if(ImGui::Selectable("BaseAnimation",d.active_layer<0))command({{"op","layerSelect"},{"index",-1}});remember("BaseAnimation");
  for(int i=0;i<int(d.layers.size());i++){
    auto l=d.layers[i];ImGui::PushID(2000+i);if(ImGui::Selectable(l["name"].get<std::string>().c_str(),d.active_layer==i))command({{"op","layerSelect"},{"index",i}});remember(("Layer "+std::to_string(i)).c_str());
    float w=l["weight"];ImGui::SetNextItemWidth(260);if(ImGui::SliderFloat("Weight",&w,0,1))command({{"op","layerSet"},{"index",i},{"weight",w}});remember(("Layer weight "+std::to_string(i)).c_str());ImGui::SameLine();bool mute=l["mute"];if(ImGui::Checkbox("Mute",&mute))command({{"op","layerSet"},{"index",i},{"mute",mute}});remember(("Layer mute "+std::to_string(i)).c_str());ImGui::PopID();
  }
  ImGui::TextWrapped("Channel Box and Record pose key write the selected layer. Additive values are offsets; override values are absolute components. Base curves are preserved.");
  ImGui::SeparatorText("Graph comparison joints");
  if(ImGui::Button("Add selected joint to graph")){if(std::find(graph_joints.begin(),graph_joints.end(),engine.selected)==graph_joints.end())graph_joints.push_back(engine.selected);graph=true;}remember("Add selected joint to graph");
  ImGui::SameLine();if(ImGui::Button("Clear graph comparison"))graph_joints.clear();remember("Clear graph comparison");
  for(int j:graph_joints)if(j<int(d.joints.size()))ImGui::BulletText("%s",d.joints[j].name.c_str());
  ImGui::TextWrapped("%s",status.c_str());
  ImGui::End();
}
}

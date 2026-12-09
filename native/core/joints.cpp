#include "document.hpp"
namespace studio {
std::vector<Matrix> Document::rest_world() const {
  std::vector<Matrix> result;
  for(auto &j:joints)result.push_back(j.parent<0?j.bind:multiply(result.at(j.parent),j.bind));
  return result;
}
bool Document::joint_command(const Json &cmd){
  auto op=cmd.at("op").get<std::string>();
  if(op!="jointCreate"&&op!="jointPosition")return false;
  if(!draft.empty())throw std::runtime_error("Record or revert unrecorded pose before editing rest joints");
  auto p=cmd.at("position").get<std::array<float,3>>();
  for(float v:p)validate_value(v,0);
  auto before=rest_world();
  int index=op=="jointCreate"?int(joints.size()):cmd.at("joint").get<int>();
  if(op=="jointPosition"&&(index<0||index>=int(joints.size())))throw std::runtime_error("Invalid joint");
  int parent=op=="jointCreate"?cmd.value("parent",-1):joints[index].parent;
  if(parent< -1||parent>=index)throw std::runtime_error("Choose a valid parent or Root");
  if(cmd.value("world",false)&&parent>=0)p=point(inverse(before[parent]),p);
  for(float v:p)validate_value(v,0);
  if(op=="jointCreate"){
    if(joints.size()>=2048)throw std::runtime_error("Joint limit: 2048");
    auto name=cmd.value("name",std::string("Joint"));
    if(name.empty()||name.size()>120)throw std::runtime_error("Joint name must contain 1-120 characters");
    auto used=[&](const std::string &s){for(auto &j:joints)if(j.name==s)return true;return false;};
    auto original=name;for(int n=2;used(name);n++)name=original+"_"+std::to_string(n);
    Joint j{name};j.parent=parent;for(int c=6;c<9;c++)j.channels[c].value=1;
    joints.push_back(j);
    for(auto &layer:layer_channels)layer.push_back({});
  }
  for(int a=0;a<3;a++)joints[index].bind[12+a]=p[a];
  auto after=rest_world();
  // Keep imported skin's bind-space correction when changing a rest pivot.
  for(size_t i=0;i<before.size();i++)if(joints[i].custom_inverse_bind)
    joints[i].inverse_bind=multiply(inverse(after[i]),multiply(before[i],joints[i].inverse_bind));
  for(auto &j:joints)for(auto m:{j.bind,j.inverse_bind})for(float v:m)validate_value(v,0);
  rig_edited=true;evaluate_scene();return true;
}
}

#include "imports.hpp"
#include <set>
namespace studio {
Joint imported_joint(const Json &model){Joint j{model.at("name")};auto pivot=model.value("pivot",std::array<float,3>{0,0,0});for(int a=0;a<3;a++)j.bind[12+a]=pivot[a];return j;}
std::vector<Joint> imported_joints(const Json &model,int offset){
 if(!model.contains("rig"))return {imported_joint(model)};
 std::vector<Joint> out{Joint{model.at("name")}};
 for(auto &node:model.at("rig")){
  Joint j; j.name=model.at("name").get<std::string>()+":"+node.at("name").get<std::string>();
  j.parent=offset+1+node.at("parent").get<int>(); j.bind=node.at("bind").get<Matrix>();
  if(node.contains("inverseBind")){j.custom_inverse_bind=true;j.inverse_bind=node.at("inverseBind").get<Matrix>();}
  out.push_back(j);
 }
 return out;
}
int validate_imports(const Json &models,const std::vector<Joint> &base){
 if(!models.is_array()||models.size()>32)throw std::runtime_error("Import limit: 32 models");
 std::set<std::string> names;for(auto &j:base)names.insert(j.name);
 int total=0;
 for(auto &m:models){
  auto name=m.at("name").get<std::string>();if(name.empty()||name.size()>120||!names.insert(name).second)throw std::runtime_error("Invalid or duplicate imported name");
  if(m.contains("rig")){
   auto &rig=m.at("rig");if(!rig.is_array()||rig.empty()||rig.size()>256)throw std::runtime_error("Import limit: 256 transform nodes");
   auto js=imported_joints(m,0);for(size_t j=1;j<js.size();j++){
    auto &node=js[j];if(node.parent<0||node.parent>=int(j)||!names.insert(node.name).second)throw std::runtime_error("Invalid imported hierarchy or name");
    for(auto matrix:{node.bind,node.inverse_bind}){for(float f:matrix)if(!std::isfinite(f)||std::abs(f)>10000)throw std::runtime_error("Invalid imported matrix");inverse(matrix);}
   }
   if(m.at("owners").size()!=m.at("positions").size()/3||m.at("weights").size()!=m.at("owners").size())throw std::runtime_error("Invalid imported skin size");
   for(size_t v=0;v<m.at("owners").size();v++){auto ids=m.at("owners")[v].get<std::array<int,4>>();auto ws=m.at("weights")[v].get<std::array<float,4>>();float total=0;for(int k=0;k<4;k++){if(!std::isfinite(ws[k])||ws[k]<0||ids[k]<0||ids[k]>=int(js.size()))throw std::runtime_error("Invalid skin influence");total+=ws[k];}if(std::abs(total-1)>1e-4f)throw std::runtime_error("Skin weights must sum to one");}
  }
  for(float v:m.value("pivot",std::array<float,3>{0,0,0}))if(!std::isfinite(v)||std::abs(v)>10000)throw std::runtime_error("Invalid imported pivot");
  auto &p=m.at("positions"),&n=m.at("normals"),&ix=m.at("indices"),&colors=m.at("colors");
  if(!p.is_array()||p.empty()||p.size()%3||!n.is_array()||n.size()!=p.size()||!ix.is_array()||ix.empty()||ix.size()%3||!colors.is_array()||colors.size()!=ix.size())throw std::runtime_error("Invalid imported triangle mesh");
  total+=int(p.size()/3);if(total>65536||ix.size()>393216)throw std::runtime_error("Import limit: 65536 vertices and 131072 triangles");
  for(auto &array:{p,n})for(auto &v:array){float f=v.get<float>();if(!std::isfinite(f)||std::abs(f)>10000)throw std::runtime_error("Invalid imported vertex or normal");}
  for(auto &v:ix){if(!v.is_number_integer()||v.get<int>()<0||v.get<size_t>()>=p.size()/3)throw std::runtime_error("Invalid imported index");}
  for(auto &v:colors){float f=v.get<float>();if(!std::isfinite(f)||f<0||f>1)throw std::runtime_error("Invalid imported base color");}
 }
 return total;
}
bool Document::import_command(const Json &cmd){
 if(!draft.empty())throw std::runtime_error("Record or revert unrecorded channels before importing");
 auto mesh=cmd.at("mesh");std::string original=mesh.at("name"),name=original;
 auto used=[&](const std::string &s){for(auto &j:joints)if(j.name==s)return true;return false;};
 for(int suffix=2;used(name);suffix++)name=original+"_"+std::to_string(suffix);
 mesh["name"]=name;auto next=save();auto models=imports;models.push_back(mesh);validate_imports(models,base_joints);
 if(rig_edited){mesh["jointOffset"]=joints.size();models.back()=mesh;}
 next["imports"]=models;Document stub;auto js=imported_joints(mesh,0);stub.initialize(js);auto nodes=stub.save()["joints"];
 if(next.contains("rigSchema"))for(auto &j:imported_joints(mesh,int(joints.size())))next["rigSchema"].push_back({{"name",j.name},{"parent",j.parent},{"bind",j.bind},{"customInverseBind",j.custom_inverse_bind},{"inverseBind",j.inverse_bind}});
 if(mesh.contains("animationChannels")){auto &cs=mesh.at("animationChannels");if(cs.size()!=nodes.size())throw std::runtime_error("Invalid imported animation schema");for(size_t i=0;i<nodes.size();i++)nodes[i]["channels"]=cs[i];}
 if(mesh.value("animationEnd",1)>end)throw std::runtime_error("Imported clip exceeds shot length; extend shot before importing");
 for(auto &node:nodes)next["joints"].push_back(node);
 for(auto &layer:next["layers"])for(size_t i=0;i<js.size();i++){Json cs=Json::array();for(int c=0;c<9;c++)cs.push_back({{"value",0},{"authored",false},{"keys",Json::array()}});layer["channels"].push_back(cs);}
 Document candidate=*this;candidate.load(next);checkpoint();load(next);return true;
}
}

#include "imports.hpp"
#include <set>
namespace studio {
Joint imported_joint(const Json &model){Joint j{model.at("name")};auto pivot=model.value("pivot",std::array<float,3>{0,0,0});for(int a=0;a<3;a++)j.bind[12+a]=pivot[a];return j;}
int validate_imports(const Json &models,const std::vector<Joint> &base){
 if(!models.is_array()||models.size()>32)throw std::runtime_error("Import limit: 32 models");
 std::set<std::string> names;for(auto &j:base)names.insert(j.name);
 int total=0;
 for(auto &m:models){
  auto name=m.at("name").get<std::string>();if(name.empty()||name.size()>120||!names.insert(name).second)throw std::runtime_error("Invalid or duplicate imported name");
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
 next["imports"]=models;Document stub;stub.initialize({Joint{name}});next["joints"].push_back(stub.save()["joints"][0]);
 for(auto &layer:next["layers"]){Json cs=Json::array();for(int c=0;c<9;c++)cs.push_back({{"value",0},{"authored",false},{"keys",Json::array()}});layer["channels"].push_back(cs);}
 Document candidate=*this;candidate.load(next);checkpoint();load(next);return true;
}
}

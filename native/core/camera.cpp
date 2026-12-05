#include "camera.hpp"
#include <set>
namespace studio {
void validate_camera_pose(const CameraPose &p){
  for(float v:p)if(!std::isfinite(v)||std::abs(v)>10000)throw std::runtime_error("Invalid camera transform");
  if(p[6]<10||p[6]>300)throw std::runtime_error("Focal length must be 10..300 mm");
}
CameraPose camera_pose(const ShotCamera &c,float f){CameraPose p;for(int i=0;i<7;i++)p[i]=evaluate(c.channels[i],f);validate_camera_pose(p);return p;}
nlohmann::json save_cameras(const std::vector<ShotCamera>&cs){
  auto out=nlohmann::json::array();for(auto &c:cs){auto channels=nlohmann::json::array();for(auto &ch:c.channels){auto keys=nlohmann::json::array();for(auto &k:ch.keys)keys.push_back({{"frame",k.frame},{"value",k.value},{"mode",k.mode}});channels.push_back({{"value",ch.value},{"keys",keys}});}out.push_back({{"name",c.name},{"channels",channels}});}return out;
}
std::vector<ShotCamera> load_cameras(const nlohmann::json &data,int end){
  if(!data.is_array()||data.size()>32)throw std::runtime_error("Invalid cameras");std::vector<ShotCamera> out;std::set<std::string> names;
  for(auto &src:data){ShotCamera c;c.name=src.at("name");if(c.name.empty()||c.name.size()>80||!names.insert(c.name).second||src.at("channels").size()!=7)throw std::runtime_error("Invalid camera schema");
    for(int i=0;i<7;i++){auto &ch=c.channels[i];auto &s=src["channels"][i];ch.value=s.at("value");if(s.at("keys").size()>2400)throw std::runtime_error("Too many camera keys");int previous=0;for(auto &k:s["keys"]){Key key{k.at("frame"),k.at("value"),k.at("mode")};if(key.frame<=previous||key.frame>end||(key.mode!="linear"&&key.mode!="smooth"&&key.mode!="step"))throw std::runtime_error("Invalid camera key");previous=key.frame;CameraPose p{0,0,0,0,0,0,35};p[i]=key.value;validate_camera_pose(p);ch.keys.push_back(key);}CameraPose p{0,0,0,0,0,0,35};p[i]=ch.value;validate_camera_pose(p);}
    out.push_back(c);
  }return out;
}
}

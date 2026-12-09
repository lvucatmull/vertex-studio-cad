#include "document.hpp"
#include "rendering.hpp"
#include "imports.hpp"
#include <algorithm>
namespace studio {
Json Document::save() const {
  Json ns = Json::array();
  for (const auto &j : joints) {
    Json channels = Json::array();
    for (const auto &c : j.channels) {
      Json keys = Json::array();
      for (auto &k : c.keys) {
        Json saved={{"frame",k.frame},{"value",k.value},{"mode",k.mode}};
        if(k.mode=="cubic" || k.inSlope!=0 || k.outSlope!=0) {
          saved["inSlope"]=k.inSlope; saved["outSlope"]=k.outSlope;
        }
        keys.push_back(saved);
      }
      channels.push_back({{"value", c.value}, {"keys", keys}});
    }
    Json node={{"name",j.name},{"channels",channels}};
    Json rules=Json::array();bool any=false;
    for(auto &r:j.localRules){rules.push_back({{"locked",r.locked},{"lockValue",r.lockValue},{"minEnabled",r.minEnabled},{"maxEnabled",r.maxEnabled},{"minimum",r.minimum},{"maximum",r.maximum}});any|=r.locked||r.minEnabled||r.maxEnabled||r.minimum!=-180||r.maximum!=180;}
    if(any)node["localRules"]=rules;
    ns.push_back(node);
  }
  Json ls=layers;
  for(size_t l=0;l<ls.size();l++){ls[l]["channels"]=Json::array();for(auto &joint:layer_channels[l]){Json cs=Json::array();for(auto &ch:joint){Json ks=Json::array();for(auto &k:ch.keys)ks.push_back({{"frame",k.frame},{"value",k.value},{"mode",k.mode},{"inSlope",k.inSlope},{"outSlope",k.outSlope}});cs.push_back({{"value",ch.value},{"authored",ch.authored},{"keys",ks}});}ls[l]["channels"].push_back(cs);}}
  Json offsets=Json::array();
  for(auto &[id,delta]:vertex_offsets) offsets.push_back({{"vertex",id},{"offset",delta}});
  Json result={{"rendering",rendering},{"lights",lights},{"vertexOffsets",offsets},{"ik",ik},{"constraints",constraints},{"layers",ls},{"activeLayer",active_layer},{"format", "animation-studio"},
          {"version", 2},
          {"model", model},
          {"name", name},
          {"end", end},
          {"fps", fps},
          {"frame", frame},
          {"camera", camera},
          {"joints", ns}};
  if(!cameras.empty()){result["cameras"]=save_cameras(cameras);result["renderCamera"]=render_camera;}
  if(!imports.empty())result["imports"]=imports;
  if(!review_markers.empty())result["reviewMarkers"]=review_markers;
  if(rig_edited){result["rigSchema"]=Json::array();for(auto &j:joints)result["rigSchema"].push_back({{"name",j.name},{"parent",j.parent},{"bind",j.bind},{"customInverseBind",j.custom_inverse_bind},{"inverseBind",j.inverse_bind}});}
  return result;
}
void Document::load(const Json &data) {
  if (data.at("format") != "animation-studio" || (data.at("version") != 1 && data.at("version") != 2) ||
      data.at("model") != model)
    throw std::runtime_error("Unsupported project format or model");
  auto nextImports=data.value("imports",Json::array());
  int baseVertices=base_vertex_count>=0?base_vertex_count:vertex_count;
  int nextVertices=baseVertices+validate_imports(nextImports,base_joints);
  int newEnd = data.at("end"), newFps = data.at("fps");
  float newFrame = data.at("frame");
  if (newEnd < 2 || newEnd > 2400 || newFps < 1 || newFps > 60 || !std::isfinite(newFrame) ||
      newFrame < 1 || newFrame > newEnd)
    throw std::runtime_error("Invalid shot range");
  auto nextMarkers=data.value("reviewMarkers",Json::array());if(!nextMarkers.is_array()||nextMarkers.size()>128)throw std::runtime_error("Review marker limit: 128");for(auto &m:nextMarkers){int f=m.at("frame");auto label=m.at("name").get<std::string>();if(f<1||f>newEnd||label.empty()||label.size()>120)throw std::runtime_error("Invalid review marker");}
  Json nextRendering=data.value("rendering",default_rendering()),nextLights=data.value("lights",default_lights());
  validate_rendering(nextRendering,nextLights);
  std::map<int,std::array<float,3>> offsets;
  const auto edits=data.value("vertexOffsets",Json::array());
  if(!edits.is_array() || edits.size()>size_t(nextVertices))throw std::runtime_error("Invalid vertex edits");
  for(auto &edit:edits){int id=edit.at("vertex");auto delta=edit.at("offset").get<std::array<float,3>>();
    if(id<0||id>=nextVertices||offsets.count(id))throw std::runtime_error("Invalid vertex index");
    for(float v:delta)if(!std::isfinite(v)||std::abs(v)>100)throw std::runtime_error("Invalid vertex offset");
    offsets[id]=delta;
  }
  auto copy = base_joints;
  for(auto &m:nextImports){auto js=imported_joints(m,int(copy.size()));copy.insert(copy.end(),js.begin(),js.end());}
  if(data.contains("rigSchema")){
    auto &schema=data.at("rigSchema");
    if(!schema.is_array()||schema.size()<copy.size()||schema.size()>16384)throw std::runtime_error("Invalid rig schema size");
    std::vector<Joint> edited;
    for(size_t i=0;i<schema.size();i++){
      auto &s=schema[i];Joint j{s.at("name")};j.parent=s.at("parent");j.bind=s.at("bind").get<Matrix>();j.custom_inverse_bind=s.value("customInverseBind",false);j.inverse_bind=s.value("inverseBind",identity());
      if(j.name.empty()||j.parent< -1||j.parent>=int(i))throw std::runtime_error("Invalid rig hierarchy");
      if(i<base_joints.size()&&(j.name!=base_joints[i].name||j.parent!=base_joints[i].parent))throw std::runtime_error("Base hierarchy must be preserved");
      for(auto &prior:edited)if(prior.name==j.name)throw std::runtime_error("Duplicate joint name");
      for(auto m:{j.bind,j.inverse_bind}){for(float v:m)validate_value(v,0);inverse(m);if(m[3]!=0||m[7]!=0||m[11]!=0||m[15]!=1)throw std::runtime_error("Invalid affine bind");}
      edited.push_back(j);
    }copy=std::move(edited);
  }
  int importOffset=int(base_joints.size());
  for(auto &m:nextImports){int offset=m.value("jointOffset",importOffset);auto expected=imported_joints(m,offset);if(offset<int(base_joints.size())||size_t(offset)+expected.size()>copy.size())throw std::runtime_error("Invalid imported joint offset");for(size_t i=0;i<expected.size();i++)if(copy[offset+i].name!=expected[i].name||copy[offset+i].parent!=expected[i].parent)throw std::runtime_error("Imported hierarchy must be preserved");importOffset=offset+int(expected.size());}
  const auto &ns = data.at("joints");
  if (ns.size() != copy.size())
    throw std::runtime_error("Joint count mismatch");
  for (size_t i = 0; i < copy.size(); i++) {
    copy[i].localRules={};
    if(ns[i].contains("localRules")){
      auto &rules=ns[i]["localRules"];if(!rules.is_array()||rules.size()!=6)throw std::runtime_error("Invalid local rules");
      for(int c=0;c<6;c++){
        auto &r=copy[i].localRules[c];auto &src=rules[c];
        r.locked=src.at("locked");r.lockValue=src.at("lockValue");r.minEnabled=src.at("minEnabled");r.maxEnabled=src.at("maxEnabled");r.minimum=src.at("minimum");r.maximum=src.at("maximum");
        validate_value(r.lockValue,c);validate_value(r.minimum,c);validate_value(r.maximum,c);
        if((c<3&&(r.minEnabled||r.maxEnabled))||(r.minEnabled&&r.maxEnabled&&r.minimum>r.maximum)||(r.locked&&((r.minEnabled&&r.lockValue<r.minimum)||(r.maxEnabled&&r.lockValue>r.maximum))))throw std::runtime_error("Invalid local rule range");
      }
    }
    if (ns[i].at("name") != copy[i].name || ns[i].at("channels").size() != 9)
      throw std::runtime_error("Joint schema mismatch");
    for (int c = 0; c < 9; c++) {
      auto &ch = copy[i].channels[c];
      const auto &src = ns[i]["channels"][c];
      ch.value = src.at("value");
      validate_value(ch.value, c);
      ch.keys.clear();
      if (src.at("keys").size() > 2400)
        throw std::runtime_error("Too many keys");
      for (const auto &k : src["keys"]) {
        Key key{k.at("frame"), k.at("value"), k.at("mode")};
        key.inSlope=k.value("inSlope",0.f); key.outSlope=k.value("outSlope",0.f);
        if(!std::isfinite(key.inSlope) || !std::isfinite(key.outSlope) ||
           std::abs(key.inSlope)>10000 || std::abs(key.outSlope)>10000)
          throw std::runtime_error("Invalid tangent slope");
        validate_value(key.value, c);
        if (key.frame < 1 || key.frame > newEnd || !valid_mode(key.mode))
          throw std::runtime_error("Invalid key");
        ch.keys.push_back(key);
      }
      sort(ch);
      for (size_t k = 1; k < ch.keys.size(); k++)
        if (ch.keys[k].frame == ch.keys[k - 1].frame)
          throw std::runtime_error("Duplicate key frame");
    }
  }
  std::string newName = data.at("name");
  if (newName.size() > 200)
    throw std::runtime_error("Project name too long");
  auto nextCameras=load_cameras(data.value("cameras",Json::array()),newEnd);
  int nextRender=data.value("renderCamera",-1);
  if(nextRender < -1 || nextRender>=int(nextCameras.size()))throw std::runtime_error("Invalid render camera");
  auto newCamera = data.value("camera", std::array<float, 3>{.72f, .36f, 5.f});
  for (float v : newCamera)
    if (!std::isfinite(v))
      throw std::runtime_error("Invalid camera");
  if (std::abs(newCamera[0]) > 1000 || std::abs(newCamera[1]) > 1.25f || newCamera[2] < 2 ||
      newCamera[2] > 30)
    throw std::runtime_error("Camera out of range");
  Document controls=*this;controls.ik=data.value("ik",Json::array());controls.constraints=data.value("constraints",Json::array());controls.layers=data.value("layers",Json::array());controls.active_layer=data.value("activeLayer",-1);controls.layer_channels.clear();
  controls.joints=copy;controls.end=newEnd;controls.validate_controls();
  for(auto &l:controls.layers){if(l.at("channels").size()!=copy.size())throw std::runtime_error("Layer joint count");std::vector<std::array<Channel,9>> channels(copy.size());for(size_t j=0;j<copy.size();j++){if(l["channels"][j].size()!=9)throw std::runtime_error("Layer channels");for(int c=0;c<9;c++){auto &dst=channels[j][c];auto &src=l["channels"][j][c];dst.value=src.at("value");dst.authored=src.value("authored",true);if(!std::isfinite(dst.value)||std::abs(dst.value)>10000)throw std::runtime_error("Layer value");for(auto &k:src.at("keys")){Key key{k.at("frame"),k.at("value"),k.at("mode")};key.inSlope=k.value("inSlope",0.f);key.outSlope=k.value("outSlope",0.f);if(key.frame<1||key.frame>newEnd||!valid_mode(key.mode)||!std::isfinite(key.value)||!std::isfinite(key.inSlope)||!std::isfinite(key.outSlope)||std::abs(key.value)>10000)throw std::runtime_error("Invalid layer key");dst.keys.push_back(key);}sort(dst);for(size_t n=1;n<dst.keys.size();n++)if(dst.keys[n-1].frame==dst.keys[n].frame)throw std::runtime_error("Duplicate layer key");}}controls.layer_channels.push_back(channels);l.erase("channels");}
  controls.joints=copy;controls.draft.clear();controls.frame=newFrame;controls.evaluate_scene();
  ik=controls.ik;constraints=controls.constraints;layers=controls.layers;active_layer=controls.active_layer;layer_channels=std::move(controls.layer_channels);
  rendering=std::move(nextRendering);lights=std::move(nextLights);
  vertex_offsets=std::move(offsets);
  draft.clear();
  joints = std::move(copy);
  rig_edited=data.contains("rigSchema");
  review_markers=std::move(nextMarkers);
  imports=std::move(nextImports);base_vertex_count=baseVertices;vertex_count=nextVertices;
  name = newName;
  end = newEnd;
  fps = newFps;
  frame = newFrame;
  camera = newCamera;
  cameras=std::move(nextCameras);render_camera=nextRender;
  world=std::move(controls.world);skin=std::move(controls.skin);solved=std::move(controls.solved);
}
} // namespace studio

#include "document.hpp"
#include "rendering.hpp"
#include <algorithm>
namespace studio {
void Document::require_unlocked(int j,int c) const {
  if(c<6&&joints.at(j).localRules.at(c).locked)throw std::runtime_error("Local channel is locked");
}
float Document::restricted(int j,int c,float v) const {
  if(c>=6)return v;
  const auto &r=joints[j].localRules[c];
  if(r.locked)return r.lockValue;
  if(c>=3){if(r.minEnabled)v=std::max(v,r.minimum);if(r.maxEnabled)v=std::min(v,r.maximum);}
  return v;
}
bool Document::has_local_rules(int j) const {
  for(auto &r:joints[j].localRules)if(r.locked||r.minEnabled||r.maxEnabled)return true;
  return false;
}
float Document::posed(int j, int c) const {
  auto result=solved.find({j,c});if(result!=solved.end())return result->second;
  auto it = draft.find({j, c});
  if(it != draft.end()) return restricted(j,c,it->second);
  float v=evaluate(joints[j].channels[c],frame);
  for(size_t l=0;l<layers.size();++l) if(!layers[l].value("mute",false)) {
    float w=layers[l].value("weight",1.f); auto &ch=layer_channels[l][j][c];
    if(ch.keys.empty() && !ch.authored) continue;
    float x=evaluate(ch,frame);
    if(layers[l].value("mode",std::string("additive"))=="override") v=v*(1-w)+x*w;
    else v+=x*w;
  }
  return restricted(j,c,v);
}
void Document::initialize(std::vector<Joint> nodes) {
  rig_edited=false;
  cameras.clear();render_camera=-1;
  rendering=default_rendering();lights=default_lights();
  vertex_offsets.clear();vertex_count=0;
  joints = std::move(nodes);
  base_joints=joints;imports=Json::array();review_markers=Json::array();base_vertex_count=-1;
  ik=constraints=layers=Json::array(); layer_channels.clear(); active_layer=-1; draft.clear();
  for (auto &j : joints)
    for (int c = 6; c < 9; c++)
      j.channels[c].value = 1;
  past.clear();
  future.clear();
  frame = 1;
  evaluate_scene();
}
void Document::evaluate_scene() {
  solved.clear();
  world.resize(joints.size());
  skin.resize(joints.size());
  std::vector<Matrix> rest(joints.size());
  for (size_t i = 0; i < joints.size(); i++) {
    const auto &j = joints[i];
    std::array<float, 9> values;
    for (int c = 0; c < 9; c++)
      { values[c] = posed(int(i), c);validate_value(values[c],c); }
    Matrix local = multiply(j.bind, trs(values));
    world[i] = j.parent < 0 ? local : multiply(world.at(j.parent), local);
    rest[i] = j.parent < 0 ? j.bind : multiply(rest.at(j.parent), j.bind);
    skin[i] = multiply(world[i], j.custom_inverse_bind ? j.inverse_bind : inverse(rest[i]));
  }
  evaluate_controls();
  for(size_t i=0;i<joints.size();++i) skin[i]=multiply(world[i],joints[i].custom_inverse_bind ? joints[i].inverse_bind : inverse(rest[i]));
}
bool Document::valid_mode(const std::string &m) {
  return m == "linear" || m == "smooth" || m == "step" || m == "cubic";
}
void Document::validate_value(float v, int c) {
  if (!std::isfinite(v) || std::abs(v) > 10000 || (c >= 6 && (v < 0.01 || v > 100)))
    throw std::runtime_error("Channel value out of range");
}
void Document::sort(Channel &c) {
  std::sort(c.keys.begin(), c.keys.end(), [](auto &a, auto &b) { return a.frame < b.frame; });
}
Json Document::state() const {
  Json out = save();
  if(render_camera>=0)out["evaluatedCamera"]=camera_pose(cameras.at(render_camera),frame);
  out["draftCount"] = draft.size();
  out["undo"] = past.size();
  out["redo"] = future.size();
  out["evaluated"] = Json::array();
  out["world"] = Json::array();
  for (size_t i = 0; i < joints.size(); i++) {
    std::array<float, 9> v;
    for (int c = 0; c < 9; c++)
      v[c] = posed(int(i), c);
    out["evaluated"].push_back(v);
    out["world"].push_back(world[i]);
  }
  return out;
}
} // namespace studio

#include "document.hpp"
#include "rendering.hpp"
#include <algorithm>
namespace studio {
Json Document::history_state() const {
  auto result = save();
  result["_draft"] = Json::array();
  for (auto &[index, v] : draft)
    result["_draft"].push_back({index.first, index.second, v});
  return result;
}
void Document::checkpoint() {
  past.push_back(history_state());
  if (past.size() > 100)
    past.erase(past.begin());
  future.clear();
}
void Document::command(const Json &cmd) {
  std::string op = cmd.at("op");
  if(op=="importModel"){import_command(cmd);return;}
  if (op == "seek") {
    draft.clear();
    frame = std::clamp(cmd.at("frame").get<float>(), 1.f, float(end));
    evaluate_scene();
    return;
  }
  if (op == "undo" || op == "redo") {
    auto &from = op == "undo" ? past : future;
    auto &to = op == "undo" ? future : past;
    if (!from.empty()) {
      auto data = from.back();
      to.push_back(history_state());
      load(data);
      if (data.contains("_draft"))
        for (auto &v : data["_draft"])
          draft[{v[0].get<int>(), v[1].get<int>()}] = v[2].get<float>();
      evaluate_scene();
      from.pop_back();
    }
    return;
  }
  if (op == "poseValue" && active_layer>=0) { auto c=cmd;c["op"]="value";command(c);return; }
  if (op == "poseValue") {
    int j = cmd.at("joint"), c = cmd.at("channel");
    float v = cmd.at("value");
    if (j < 0 || j >= int(joints.size()) || c < 0 || c > 8)
      throw std::runtime_error("Invalid channel");
    validate_value(v, c);
    require_unlocked(j,c);
    draft[{j, c}] = v;
    evaluate_scene();
    return;
  }
  if(op=="selectedKeys"){
    Document next=*this;
    auto selection=cmd.at("channels");
    if(!selection.is_array() || selection.empty())throw std::runtime_error("Select at least one channel");
    for(auto &entry:selection){
      int j=entry.at("joint"),c=entry.at("channel");
      if(j<0||j>=int(joints.size())||c<0||c>8)throw std::runtime_error("Invalid channel");
      require_unlocked(j,c);
      float value=draft.count({j,c})?layer_value_for_pose(j,c,posed(j,c)):(active_layer<0?posed(j,c):evaluate(curve(j,c),frame));
      next.upsert(next.editable(j,c),int(std::round(frame)),value,"linear",false);
      next.draft.erase({j,c});
    }
    next.evaluate_scene();
    if(next.save()==save() && next.draft==draft)return;
    checkpoint();
    auto pending=next.draft;load(next.save());draft=std::move(pending);evaluate_scene();return;
  }
  if (op == "poseKey") {
    Document next=*this;
    for (int j = 0; j < int(joints.size()); j++)
      for (int c = 0; c < 9; c++)
        if(c>=6||!joints[j].localRules[c].locked)
        if(active_layer<0 || curve(j,c).authored || !curve(j,c).keys.empty() || draft.count({j,c})) {
          float value=draft.count({j,c})?layer_value_for_pose(j,c,posed(j,c)):(active_layer<0?posed(j,c):evaluate(curve(j,c),frame));
          next.upsert(next.editable(j,c),int(std::round(frame)),value,"linear",false);
        }
    next.draft.clear();next.evaluate_scene();
    if(next.save()==save() && draft.empty())return;
    checkpoint();load(next.save());return;
  }
  if (op == "key" && !draft.empty()) {
    int j = cmd.at("joint"), c = cmd.at("channel");
    if (j < 0 || j >= int(joints.size()) || c < 0 || c > 8)
      throw std::runtime_error("Invalid channel");
    float v = layer_value_for_pose(j,c,posed(j, c));
    require_unlocked(j,c);
    checkpoint();
    upsert(editable(j,c), int(std::round(frame)), v, "linear", false);
    draft.erase({j, c});
    evaluate_scene();
    return;
  }
  // Validate mutations on a temporary document so invalid input is atomic, including history.
  Document next = *this;
  next.past.clear();
  next.future.clear();
  next.mutate(cmd);
  if (next.save() == save()) return;
  checkpoint();
  load(next.save());
  if(op=="retime" || op=="tweenKeys" || op=="localRule" || op=="reviewMarker" || op=="renderSettings" || op=="lights") { draft=next.draft; evaluate_scene(); }
}
void Document::mutate(const Json &cmd) {
  if(joint_command(cmd))return;
  if(camera_command(cmd))return;
  std::string op = cmd.at("op");
  if(op=="reviewMarker"){
    int at=cmd.value("frame",int(std::round(frame)));std::string label=cmd.value("name",std::string("Review"));
    if(at<1||at>end||label.empty()||label.size()>120)throw std::runtime_error("Invalid review marker");
    auto it=std::find_if(review_markers.begin(),review_markers.end(),[&](const Json&m){return m.at("frame")==at;});
    if(cmd.value("remove",false)){if(it!=review_markers.end())review_markers.erase(it);}
    else if(it!=review_markers.end())(*it)["name"]=label;
    else {if(review_markers.size()>=128)throw std::runtime_error("Review marker limit: 128");review_markers.push_back({{"frame",at},{"name",label}});}
    std::sort(review_markers.begin(),review_markers.end(),[](const Json&a,const Json&b){return a.at("frame").get<int>()<b.at("frame").get<int>();});return;
  }
  if(op=="localRule"){
    int j=cmd.at("joint"),c=cmd.at("channel");
    if(j<0||j>=int(joints.size())||c<0||c>=6)throw std::runtime_error("Local rule requires translation or rotation channel");
    auto &r=joints[j].localRules[c];
    bool locked=cmd.value("locked",r.locked);
    if(locked&&!r.locked)r.lockValue=posed(j,c);
    r.locked=locked;
    r.minimum=cmd.value("minimum",r.minimum);r.maximum=cmd.value("maximum",r.maximum);
    r.minEnabled=cmd.value("minEnabled",r.minEnabled);r.maxEnabled=cmd.value("maxEnabled",r.maxEnabled);
    validate_value(r.minimum,c);validate_value(r.maximum,c);
    if(c<3&&(r.minEnabled||r.maxEnabled))throw std::runtime_error("Only rotation supports bounds");
    if(r.minEnabled&&r.maxEnabled&&r.minimum>r.maximum)throw std::runtime_error("Minimum exceeds maximum");
    if(r.locked&&((r.minEnabled&&r.lockValue<r.minimum)||(r.maxEnabled&&r.lockValue>r.maximum)))throw std::runtime_error("Unlock before excluding the locked value");
    return;
  }
  if(op=="tweenKeys"){
    int f=cmd.at("frame");if(f<1||f>end)throw std::runtime_error("Invalid tween frame");
    for(auto &k:cmd.at("keys")){int j=k.at("joint"),c=k.at("channel");float v=k.at("value");if(j<0||j>=int(joints.size())||c<0||c>8)throw std::runtime_error("Invalid tween channel");require_unlocked(j,c);validate_value(v,active_layer<0?c:0);upsert(editable(j,c),f,v,"linear",false);draft.erase({j,c});}return;
  }
  if(op=="renderSettings"){rendering.update(cmd.at("settings"));validate_rendering(rendering,lights);return;}
  if(op=="lights"){lights=cmd.at("lights");validate_rendering(rendering,lights);return;}
  if(op=="vertexOffset"){
    int id=cmd.at("vertex");auto delta=cmd.at("offset").get<std::array<float,3>>();
    if(id<0||id>=vertex_count)throw std::runtime_error("Invalid vertex index");
    for(float v:delta)if(!std::isfinite(v)||std::abs(v)>100)throw std::runtime_error("Invalid vertex offset");
    if(delta==std::array<float,3>{})vertex_offsets.erase(id);else vertex_offsets[id]=delta;return;
  }
  if(control_command(cmd)) return;
  if (op == "load") {
    load(cmd.at("data"));
    return;
  }
  if (op == "shot") {
    end = cmd.value("end", end);
    fps = cmd.value("fps", fps);
    name = cmd.value("name", name);
    if (end < 2 || end > 2400 || fps < 1 || fps > 60)
      throw std::runtime_error("Invalid shot settings");
    for (auto &j : joints)
      for (auto &c : j.channels)
        for (auto &k : c.keys)
          if (k.frame > end)
            throw std::runtime_error("Shot cannot exclude existing keys");
    frame = std::min(frame, float(end));
    return;
  }
  if (op == "retime") {
    std::map<std::pair<int,int>, std::vector<int>> selection;
    int delta = cmd.at("delta");
    for (auto &r : cmd.at("keys")) {
      int j=r.at("joint"), c=r.at("channel"), f=r.at("frame");
      if(j<0 || j>=int(joints.size()) || c<0 || c>8) throw std::runtime_error("Invalid channel");
      require_unlocked(j,c);
      auto &frames=selection[{j,c}];
      if(std::find(frames.begin(),frames.end(),f)!=frames.end()) throw std::runtime_error("Duplicate selection");
      frames.push_back(f);
    }
    if(selection.empty()) throw std::runtime_error("Empty key selection");
    for(auto &[index, frames]:selection) {
      auto &ch=editable(index.first,index.second);
      for(int f:frames) {
        auto it=std::find_if(ch.keys.begin(),ch.keys.end(),[&](auto &k){return k.frame==f;});
        if(it==ch.keys.end()) throw std::runtime_error("Key no longer exists");
        if(static_cast<long long>(f)+delta<1 || static_cast<long long>(f)+delta>end) throw std::runtime_error("Key outside shot");
      }
      for(auto &k:ch.keys) if(std::find(frames.begin(),frames.end(),k.frame)!=frames.end()) k.frame+=delta;
      sort(ch);
      for(size_t i=1;i<ch.keys.size();++i) if(ch.keys[i-1].frame==ch.keys[i].frame) throw std::runtime_error("Destination already has a key");
    }
    return;
  }
  int j = cmd.at("joint"), c = cmd.at("channel");
  if (j < 0 || j >= int(joints.size()) || c < 0 || c > 8)
    throw std::runtime_error("Invalid channel");
  auto &ch = editable(j,c);
  require_unlocked(j,c);
  if (op == "value") {
    float v = cmd.at("value");
    validate_value(v, active_layer<0?c:0);
    ch.value = v;
    if (!ch.keys.empty())
      upsert(ch, int(std::round(frame)), v, "linear", false);
  } else if (op == "key")
    upsert(ch, int(std::round(frame)), evaluate(ch, frame), "linear", false);
  else if (op == "delete" || op == "move" || op == "keyEdit") {
    int f = cmd.at("from");
    auto it = std::find_if(ch.keys.begin(), ch.keys.end(), [&](auto &k) { return k.frame == f; });
    if (it == ch.keys.end())
      throw std::runtime_error("Key no longer exists");
    if (op == "delete")
      ch.keys.erase(it);
    else {
      auto key = *it;
      int dest = cmd.value("to", f);
      if (dest < 1 || dest > end)
        throw std::runtime_error("Key outside shot");
      if (dest != f &&
          std::any_of(ch.keys.begin(), ch.keys.end(), [&](auto &k) { return k.frame == dest; }))
        throw std::runtime_error("Destination already has a key");
      key.frame = dest;
      key.value = cmd.value("value", key.value);
      key.mode = cmd.value("mode", key.mode);
      key.inSlope = cmd.value("inSlope", key.inSlope);
      key.outSlope = cmd.value("outSlope", key.outSlope);
      if (!std::isfinite(key.inSlope) || !std::isfinite(key.outSlope) ||
          std::abs(key.inSlope)>10000 || std::abs(key.outSlope)>10000)
        throw std::runtime_error("Invalid tangent slope");
      validate_value(key.value, active_layer<0?c:0);
      if (!valid_mode(key.mode))
        throw std::runtime_error("Invalid interpolation");
      // An incoming handle edits the preceding segment, whose outgoing mode owns interpolation.
      if (cmd.contains("inSlope") && it != ch.keys.begin()) (it-1)->mode="cubic";
      *it = key;
      sort(ch);
    }
  } else
    throw std::runtime_error("Unknown operation");
}
void Document::upsert(Channel &c, int f, float v, std::string mode, bool replaceMode) {
  for (auto &k : c.keys)
    if (k.frame == f) {
      k.value = v;
      if (replaceMode)
        k.mode = mode;
      return;
    }
  c.keys.push_back({f, v, mode});
  sort(c);
}
} // namespace studio

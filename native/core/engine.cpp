#include "engine.hpp"
#include <algorithm>
namespace studio {
bool Engine::can_tween(const Json &selection) const {
  if(selection.empty() || drag_base || tween) return false;
  int f=int(std::round(document.frame));
  for(auto &s:selection){
    int j=s.at("joint"),c=s.at("channel");
    if(j<0||j>=int(document.joints.size())||c<0||c>8)return false;
    bool before=false,after=false;
    for(auto &k:document.curve(j,c).keys){before|=k.frame<f;after|=k.frame>f;}
    if(!before||!after)return false;
  }
  return true;
}
void Engine::command(const Json &c) {
  std::string op = c.at("op");
  if(op=="beginTween"){
    auto selection=c.at("channels");if(!can_tween(selection))throw std::runtime_error("Tweener needs a key before and after the current frame on every selected channel");
    TweenEdit edit{document,{},int(std::round(document.frame))};
    for(auto &s:selection){int j=s.at("joint"),ch=s.at("channel");auto &keys=document.curve(j,ch).keys;float a=0,b=0;for(auto &k:keys){if(k.frame<edit.frame)a=k.value;if(k.frame>edit.frame){b=k.value;break;}}edit.channels.push_back({j,ch,a,b});}
    tween=std::move(edit);playing=false;return;
  }
  if(op=="previewTween"){
    if(!tween)throw std::runtime_error("No active tweener transaction");float w=c.at("weight");if(!std::isfinite(w)||w<0||w>1)throw std::runtime_error("Invalid tweener weight");
    Document next=tween->base;Json keys=Json::array();for(auto &s:tween->channels)keys.push_back({{"joint",s.joint},{"channel",s.channel},{"value",s.before+(s.after-s.before)*w}});
    next.frame=float(tween->frame);next.command({{"op","tweenKeys"},{"keys",keys},{"frame",tween->frame}});document=std::move(next);return;
  }
  if(op=="endTween"){tween.reset();return;}
  if(op=="cancelTween"){if(tween)document=tween->base;tween.reset();return;}
  if(tween)throw std::runtime_error("Finish or cancel Tweener before another command");
  if (op == "playbackRange") {
    int first = c.at("first"), last = c.at("last");
    if (first < 1 || last > document.end || first > last)
      throw std::runtime_error("Playback range must be inside the shot");
    playback_range = {first, last};
    playback_cursor.reset();
    return;
  }
  if (op == "tick") {
    if (playing && !drag_base) {
      int first = std::clamp(playback_range[0], 1, document.end);
      int last = std::clamp(playback_range[1], first, document.end);
      float frame = playback_cursor.value_or(document.frame);
      if (std::abs(document.frame - std::clamp(frame, float(first), float(last))) > .0001f)
        frame = document.frame;
      if (frame < first || frame >= last + 1.f) frame = float(first);
      float dt = c.at("delta");
      if (!std::isfinite(dt) || dt < 0) throw std::runtime_error("Invalid time step");
      playback_cursor = first + std::fmod(frame - first + dt * document.fps, float(last-first+1));
      // Retain the fractional dwell on the final frame outside serialized frame
      // bounds, otherwise seek's clamp would prevent a full-shot loop forever.
      document.command({{"op", "seek"}, {"frame", std::min(*playback_cursor, float(last))}});
    }
    return;
  }
  if (op == "beginEdit") {
    drag_base = document;
    return;
  }
  if (op == "previewEdit") {
    if (!drag_base) throw std::runtime_error("No active edit");
    Document next = *drag_base;
    next.command(c.at("command"));
    document = std::move(next);
    return;
  }
  if (op == "beginDrag") {
    drag_base = document;
    return;
  }
  if (op == "cancelDrag") {
    if (drag_base)
      document = *drag_base;
    drag_base.reset();
    return;
  }
  if (op == "endDrag") {
    drag_base.reset();
    return;
  }
  if (op == "drag") {
    if (!drag_base)
      throw std::runtime_error("No active drag");
    Document next = *drag_base;
    next.checkpoint();
    transform_delta(next, c.at("joint"), c.at("axis"), c.at("tool"), c.at("amount"), c.value("world",false),c.value("snap",0.f));
    if (c.value("legacy", false)) {
      for (auto &[index, v] : next.draft) {
        auto &ch = next.editable(index.first,index.second);
        float raw=next.layer_value_for_pose(index.first,index.second,v);
        ch.value = raw;
        if (!ch.keys.empty())
          next.upsert(ch, int(std::round(next.frame)), raw, "linear", false);
      }
      next.draft.clear();
      next.evaluate_scene();
    }
    document = std::move(next);
    return;
  }
  if (op == "select") {
    int j = c.at("joint");
    if (j < 0 || j >= int(document.joints.size()))
      throw std::runtime_error("Invalid selection");
    selected = j;
  } else if (op == "localDelta")
    local_delta(document, c.at("joint"), c.at("axis"), c.at("tool"), c.at("amount"),
                c.value("legacy", false));
  else {
    document.command(c);
    if(op=="jointCreate")selected=int(document.joints.size())-1;
    selected=std::clamp(selected,0,int(document.joints.size())-1);
    if (op == "seek" || op == "load") playback_cursor.reset();
    playback_range[1] = std::clamp(playback_range[1], 1, document.end);
    playback_range[0] = std::clamp(playback_range[0], 1, playback_range[1]);
  }
}
Json Engine::state() const {
  auto out = document.state();
  out["selected"] = selected;
  out["playing"] = playing;
  out["tweenActive"] = tween.has_value();
  out["playbackRange"] = playback_range;
  out["rig"] = Json::array();
  for (auto &p : evaluated_rig(document))
    out["rig"].push_back({{"position", p.position}, {"parent", p.parent}, {"axes", p.axes}});
  return out;
}
} // namespace studio

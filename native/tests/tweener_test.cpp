#include "engine.hpp"
#include "skinning.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
  Engine e;Joint a,b;b.parent=0;b.bind[13]=1;e.document.initialize({a,b});
  auto &d=e.document;
  d.command({{"op","tweenKeys"},{"frame",1},{"keys",Json::array({{{"joint",0},{"channel",5},{"value",0}}})}});
  d.command({{"op","tweenKeys"},{"frame",21},{"keys",Json::array({{{"joint",0},{"channel",5},{"value",90}}})}});
  e.command({{"op","seek"},{"frame",11}});
  Json sel=Json::array({{{"joint",0},{"channel",5}}});assert(e.can_tween(sel));auto base=d.history_state();auto history=d.past.size();
  e.command({{"op","beginTween"},{"channels",sel}});
  e.command({{"op","previewTween"},{"weight",.25f}});auto first=d.world;assert(std::abs(d.posed(0,5)-22.5f)<1e-5);assert(d.frame==11);assert(d.past.size()==history+1);
  e.command({{"op","previewTween"},{"weight",.75f}});assert(std::abs(d.posed(0,5)-67.5f)<1e-5);assert(d.world[1]!=first[1]);assert(d.past.size()==history+1);
  auto released=d.history_state();auto world=d.world;e.command({{"op","endTween"}});assert(d.world==world);assert(d.history_state()==released);
  auto file=d.save();Document reopened;reopened.initialize({a,b});reopened.load(file);assert(reopened.world==d.world);
  e.command({{"op","undo"}});assert(d.history_state()==base);e.command({{"op","redo"}});assert(d.history_state()==released);
  e.command({{"op","beginTween"},{"channels",sel}});e.command({{"op","previewTween"},{"weight",0.f}});e.command({{"op","cancelTween"}});assert(d.history_state()==released);
  // Existing values, tangents, unselected channels and inactive layer remain intact.
  assert(d.joints[0].channels[5].value==0);assert(d.joints[0].channels[5].keys.front().value==0);assert(d.joints[0].channels[5].keys.back().value==90);
  assert(!e.can_tween(Json::array({{{"joint",1},{"channel",5}}})));
  e.command({{"op","layerCreate"}});e.command({{"op","tweenKeys"},{"frame",1},{"keys",Json::array({{{"joint",0},{"channel",5},{"value",10}}})}});e.command({{"op","tweenKeys"},{"frame",21},{"keys",Json::array({{{"joint",0},{"channel",5},{"value",30}}})}});
  auto baseCurves=d.save()["joints"];e.command({{"op","beginTween"},{"channels",sel}});e.command({{"op","previewTween"},{"weight",.5f}});e.command({{"op","endTween"}});assert(d.save()["joints"]==baseCurves);assert(d.curve(0,5).keys[1].value==20);
  std::cout<<"PASS Tweener Spec: frozen endpoints/frame, 25/75 live child pose, release continuity, one undo/redo, Esc cancel, reopen, missing neighbors, layer/base protection\n";
}

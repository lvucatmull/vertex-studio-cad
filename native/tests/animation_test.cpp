#include "animation.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
void near(float a,float b){assert(std::abs(a-b)<0.0001f);}
Document scene(){Document d;Joint parent;parent.name="parent";Joint child;child.name="child";child.parent=0;child.bind[13]=2;d.initialize({parent,child});return d;}
int main(){
  auto d=scene();d.command({{"op","value"},{"joint",0},{"channel",5},{"value",90}});near(d.world[1][12],-2);near(d.world[1][13],0);
  auto vertex=point(d.skin[1],{0,3,0});near(vertex[0],-3);near(vertex[1],0);
  d.command({{"op","undo"}});near(d.world[1][13],2);d.command({{"op","redo"}});near(d.world[1][12],-2);
  Channel c;c.keys={{1,0,"linear"},{11,100,"linear"}};near(evaluate(c,6),50);near(evaluate(c,0),0);near(evaluate(c,100),100);
  c.keys[0].mode="step";near(evaluate(c,6),0);near(evaluate(c,11),100);c.keys[0].mode="smooth";near(evaluate(c,3.5),15.625);
  d=scene();d.command({{"op","key"},{"joint",0},{"channel",5}});d.command({{"op","seek"},{"frame",21}});d.command({{"op","value"},{"joint",0},{"channel",5},{"value",100}});
  // Behavior: moving a key preserves its value and does not touch other channels.
  d.command({{"op","value"},{"joint",0},{"channel",0},{"value",2}});d.command({{"op","key"},{"joint",0},{"channel",0}});auto tx=d.save()["joints"][0]["channels"][0];
  d.command({{"op","move"},{"joint",0},{"channel",5},{"from",21},{"to",41}});assert(d.save()["joints"][0]["channels"][0]==tx);near(d.joints[0].channels[5].keys[1].value,100);
  d.command({{"op","seek"},{"frame",21}});near(evaluate(d.joints[0].channels[5],21),50);
  // Behavior: save/reopen is exact and bad input cannot destroy current state/history.
  auto saved=d.save();auto reopened=scene();reopened.load(Json::parse(saved.dump()));assert(reopened.save()==saved);
  auto bad=saved;bad["joints"][0]["channels"][0]["value"]="bad";auto history=d.past.size();try{d.command({{"op","load"},{"data",bad}});assert(false);}catch(...){}assert(d.save()==saved);assert(d.past.size()==history);
  try{d.command({{"op","move"},{"joint",0},{"channel",5},{"from",41},{"to",1}});assert(false);}catch(...){}assert(d.save()==saved);
  d.command({{"op","delete"},{"joint",0},{"channel",5},{"from",41}});assert(d.joints[0].channels[5].keys.size()==1);d.command({{"op","undo"}});assert(d.save()==saved);
  d.command({{"op","value"},{"joint",1},{"channel",6},{"value",2}});auto scale=trs({0,0,0,0,0,0,2,3,4});auto inv=inverse(scale);auto p=point(multiply(scale,inv),{2,3,4});near(p[0],2);near(p[1],3);near(p[2],4);
  // Spec: explicit whole-pose commits at 1/24, pending edits do not overwrite keys.
  d=scene();d.model="portfolio-human-rigged";
  d.command({{"op","poseKey"}});
  d.command({{"op","seek"},{"frame",24}});
  d.command({{"op","poseValue"},{"joint",0},{"channel",5},{"value",90}});
  d.command({{"op","poseValue"},{"joint",1},{"channel",3},{"value",40}});
  assert(d.joints[0].channels[5].keys.size()==1);near(d.posed(0,5),90);
  d.command({{"op","poseKey"}});assert(d.joints[1].channels[3].keys.size()==2);
  d.command({{"op","seek"},{"frame",12.5}});near(d.posed(0,5),45);near(d.posed(1,3),20);
  d.command({{"op","seek"},{"frame",24}});d.command({{"op","poseValue"},{"joint",0},{"channel",5},{"value",60}});
  near(d.joints[0].channels[5].keys[1].value,90);
  d.command({{"op","poseKey"}});near(d.joints[0].channels[5].keys[1].value,60);
  d.command({{"op","undo"}});near(d.joints[0].channels[5].keys[1].value,90);
  auto human=d.save();auto human2=scene();human2.model=d.model;human2.load(human);assert(human2.save()==human);
  d.command({{"op","poseValue"},{"joint",0},{"channel",5},{"value",30}});
  d.command({{"op","seek"},{"frame",1}});assert(d.draft.empty());near(d.posed(0,5),0);
  std::cout<<"PASS: hierarchy + child vertex, matrix inverse, linear/smooth/step, undo/redo, key move/collision/delete, channel independence, save/reopen, atomic invalid load\n";
}

#include "engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
static bool near(float a,float b){return std::abs(a-b)<.002f;}
static void rule(Document &d,int j,int c,Json fields){fields.update({{"op","localRule"},{"joint",j},{"channel",c}});d.command(fields);}
int main(){
  Joint root;root.name="LampRoot";
  Joint elbow;elbow.name="LampHinge";elbow.parent=0;elbow.bind[13]=1;
  Joint tip;tip.name="LampShade";tip.parent=1;tip.bind[13]=1;
  Engine e;auto &d=e.document;d.initialize({root,elbow,tip});auto legacy=d.save();
  rule(d,1,3,{{"locked",true}});rule(d,1,4,{{"locked",true}});
  rule(d,1,5,{{"minEnabled",true},{"minimum",-25},{"maxEnabled",true},{"maximum",35}});
  auto limited=d.save();d.command({{"op","undo"}});assert(!d.joints[1].localRules[5].maxEnabled);d.command({{"op","redo"}});assert(d.save()==limited);
  for(bool world:{false,true}){
    e.command({{"op","beginDrag"}});
    for(float amount:{10.f,20.f,50.f,90.f}){e.command({{"op","drag"},{"joint",1},{"axis",2},{"tool","Rotate"},{"amount",amount},{"world",world}});assert(near(d.posed(1,5),std::min(amount,35.f)));assert(near(d.world[1][0],std::cos(d.posed(1,5)*.01745329252f)));}
    e.command({{"op","cancelDrag"}});assert(d.draft.empty());
    e.command({{"op","beginDrag"}});e.command({{"op","drag"},{"joint",1},{"axis",2},{"tool","Rotate"},{"amount",-90},{"world",world}});assert(near(d.posed(1,5),-25));e.command({{"op","cancelDrag"}});
  }
  rule(d,1,5,{{"minEnabled",false}});local_delta(d,1,2,"Rotate",-90);assert(near(d.posed(1,5),-90));d.draft.clear();d.command({{"op","undo"}});assert(d.joints[1].localRules[5].minEnabled);
  d.command({{"op","poseValue"},{"joint",1},{"channel",5},{"value",200}});assert(near(d.posed(1,5),35));d.command({{"op","key"},{"joint",1},{"channel",5}});assert(near(d.joints[1].channels[5].keys[0].value,35));
  auto snapshot=d.save();try{rule(d,1,5,{{"minimum",90}});assert(false);}catch(...){}assert(d.save()==snapshot);
  rule(d,1,0,{{"locked",true}});try{d.command({{"op","value"},{"joint",1},{"channel",0},{"value",5}});assert(false);}catch(...){}
  local_delta(d,1,0,"Move",2);assert(near(d.posed(1,0),0));
  d.load(legacy);assert(!d.has_local_rules(1));
  rule(d,1,5,{{"maxEnabled",true},{"maximum",35}});
  d.joints[1].channels[5].keys={{1,0,"cubic",0,80},{24,0,"linear",-80,0}};d.frame=12;d.evaluate_scene();assert(near(d.posed(1,5),35));
  d.command({{"op","layerCreate"},{"mode","additive"}});d.command({{"op","value"},{"joint",1},{"channel",5},{"value",80}});assert(near(d.posed(1,5),35));
  d.load(legacy);rule(d,1,5,{{"minEnabled",true},{"minimum",-5},{"maxEnabled",true},{"maximum",5}});
  rule(d,1,3,{{"locked",true}});rule(d,1,4,{{"locked",true}});
  d.command({{"op","ikCreate"},{"tip",2}});d.command({{"op","ikSet"},{"index",0},{"target",{1.f,1.f,0.f}},{"pole",{0.f,0.f,1.f}}});assert(std::abs(d.posed(1,5))<=5.001f);
  assert(near(d.posed(1,3),0)&&near(d.posed(1,4),0));
  auto saved=d.save();Document reopened;reopened.initialize({root,elbow,tip});reopened.load(saved);assert(reopened.save()==saved);assert(reopened.world==d.world);
  d.load(legacy);d.command({{"op","ikCreate"},{"tip",2}});d.command({{"op","ikSet"},{"index",0},{"target",{1.f,1.f,0.f}},{"pole",{0.f,0.f,1.f}}});
  float current=d.posed(1,5);rule(d,1,5,{{"locked",true}});assert(near(d.joints[1].localRules[5].lockValue,current));assert(near(d.posed(1,5),current));
  d.load(legacy);rule(d,1,5,{{"minEnabled",true},{"minimum",-10},{"maxEnabled",true},{"maximum",10}});
  d.command({{"op","value"},{"joint",0},{"channel",5},{"value",70}});d.command({{"op","constraintCreate"},{"source",0},{"joint",1},{"type","orient"},{"maintainOffset",false}});assert(std::abs(d.posed(1,5))<=10.001f);
  std::cout<<"PASS local rules: lamp hinge, independent bounds, live local/world drag, lock, keys/overshoot/layers/IK/constraints, history, legacy and roundtrip\n";
}

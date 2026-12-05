#include "engine.hpp"
#include "skinning.hpp"
#include <cassert>
#include <iostream>
#include <source_location>
using namespace studio;
static void near(float a,float b,std::source_location loc=std::source_location::current()){if(std::abs(a-b)>=.001f)std::cerr<<loc.line()<<": "<<a<<" vs "<<b<<std::endl;assert(std::abs(a-b)<.001f);}
static float dist(Matrix a,Matrix b){return std::hypot(a[12]-b[12],a[13]-b[13],a[14]-b[14]);}
int main(){
  Engine e;Joint a,b,c,driver;a.name="root";b.name="elbow";c.name="hand";driver.name="driver";b.parent=0;c.parent=1;b.bind[12]=1;c.bind[12]=1;driver.bind[13]=3;e.document.initialize({a,b,c,driver});auto &d=e.document;
  auto baseline=d.save();e.command({{"op","ikCreate"},{"tip",2}});e.command({{"op","ikSet"},{"index",0},{"target",{1,1,0}},{"pole",{0,0,1}}});near(d.world[2][12],1);near(d.world[2][13],1);near(d.world[2][14],0);near(dist(d.world[0],d.world[1]),1);near(dist(d.world[1],d.world[2]),1);assert(d.world[1][14]>.5f);
  auto target=d.world[2];e.command({{"op","ikSet"},{"index",0},{"pole",{0,0,-1}}});assert(d.world[1][14]<-.5f);near(dist(target,d.world[2]),0);
  e.command({{"op","ikSet"},{"index",0},{"target",{100,0,0}},{"pole",{1,0,0}}});near(dist(d.world[0],d.world[2]),2);for(auto &m:d.world)for(float v:m)assert(std::isfinite(v));
  e.command({{"op","ikSet"},{"index",0},{"enabled",false}});near(d.world[2][12],2);assert(d.save()["joints"]==baseline["joints"]);
  auto beforeOverlap=d.save();bool overlap=false;try{e.command({{"op","ikSet"},{"index",0},{"enabled",true}});e.command({{"op","constraintCreate"},{"source",2},{"joint",3},{"type","point"}});}catch(...){overlap=true;}assert(overlap);e.command({{"op","load"},{"data",beforeOverlap}});
  auto file=d.save();Document reopened;reopened.initialize({a,b,c,driver});reopened.load(file);assert(reopened.world==d.world);e.command({{"op","undo"}});assert(d.ik[0]["enabled"]==true);e.command({{"op","redo"}});assert(d.ik[0]["enabled"]==false);
  e.command({{"op","ikSet"},{"index",0},{"enabled",true},{"target",{1,1,0}}});e.command({{"op","ikKey"},{"index",0}});e.command({{"op","seek"},{"frame",21}});e.command({{"op","ikSet"},{"index",0},{"target",{1,-1,0}}});e.command({{"op","seek"},{"frame",11}});near(d.world[2][12],1);near(d.world[2][13],0);assert(d.ik[0]["keys"].size()==2);e.command({{"op","load"},{"data",file}});
  e.command({{"op","constraintCreate"},{"source",3},{"joint",0},{"type","point"},{"maintainOffset",true}});near(d.world[0][13],0);e.command({{"op","value"},{"joint",3},{"channel",1},{"value",2}});near(d.world[0][13],2);near(d.world[2][13],2);
  auto stable=d.save();auto history=d.past.size();bool rejected=false;try{e.command({{"op","constraintCreate"},{"source",2},{"joint",3},{"type","point"}});}catch(...){rejected=true;}assert(rejected&&d.save()==stable&&d.past.size()==history);
  e.command({{"op","constraintCreate"},{"source",3},{"joint",0},{"type","orient"},{"maintainOffset",false}});e.command({{"op","value"},{"joint",3},{"channel",5},{"value",90}});near(d.world[0][1],1);near(d.world[2][12],0);near(d.world[2][13],4);
  e.command({{"op","layerCreate"}});e.command({{"op","value"},{"joint",3},{"channel",5},{"value",20}});near(d.posed(3,5),110);assert(d.joints[3].channels[5].value==90);
  e.command({{"op","layerSet"},{"index",0},{"weight",.5f}});near(d.posed(3,5),100);e.command({{"op","layerSet"},{"index",0},{"mute",true}});near(d.posed(3,5),90);e.command({{"op","layerSet"},{"index",0},{"mute",false},{"mode","override"}});near(d.posed(3,5),55);
  e.command({{"op","poseKey"}});e.command({{"op","seek"},{"frame",24}});e.command({{"op","value"},{"joint",3},{"channel",5},{"value",40}});e.command({{"op","poseKey"}});e.command({{"op","seek"},{"frame",12.5f}});near(d.posed(3,5),60);
  file=d.save();reopened.load(file);assert(reopened.save()==file);assert(reopened.world==d.world);
  e.command({{"op","seek"},{"frame",13}});
  // A zero override is an authored value, distinct from an empty layer channel.
  e.command({{"op","layerSet"},{"index",0},{"weight",1.f}});e.command({{"op","value"},{"joint",3},{"channel",5},{"value",0}});e.command({{"op","poseKey"}});near(d.posed(3,5),0);
  e.command({{"op","layerSet"},{"index",0},{"weight",.5f}});e.command({{"op","poseValue"},{"joint",0},{"channel",0},{"value",1}}); // raw layer input
  e.command({{"op","localDelta"},{"joint",3},{"axis",2},{"tool","Rotate"},{"amount",10}});float preview=d.posed(3,5);e.command({{"op","poseKey"}});near(d.posed(3,5),preview);
  auto baseProtected=d.save()["joints"];e.command({{"op","localDelta"},{"joint",3},{"axis",2},{"tool","Rotate"},{"amount",5}});preview=d.posed(3,5);e.command({{"op","key"},{"joint",3},{"channel",5}});near(d.posed(3,5),preview);assert(d.save()["joints"]==baseProtected);
  auto atomic=d.save();auto broken=atomic;broken["constraints"][0]["source"]=2;bool bad=false;try{d.load(broken);}catch(...){bad=true;}assert(bad&&d.save()==atomic);
  auto legacy=baseline;legacy.erase("ik");legacy.erase("constraints");legacy.erase("layers");legacy.erase("activeLayer");for(int v:{1,2}){legacy["version"]=v;reopened.load(legacy);assert(reopened.layers.empty()&&reopened.ik.empty());near(reopened.world[2][12],2);}
  Document offset;offset.initialize({a,b,c,driver});offset.command({{"op","value"},{"joint",0},{"channel",5},{"value",30}});offset.command({{"op","value"},{"joint",3},{"channel",5},{"value",90}});auto restRotation=offset.world[0];offset.command({{"op","constraintCreate"},{"source",3},{"joint",0},{"type","orient"},{"maintainOffset",true}});for(int i=0;i<16;i++)near(offset.world[0][i],restRotation[i]);offset.command({{"op","value"},{"joint",3},{"channel",5},{"value",180}});near(offset.world[0][0],-.5f);near(offset.world[0][1],std::sqrt(3.f)*.5f);
  offset.command({{"op","constraintOffset"},{"index",0},{"value",{0,0,0}}});near(offset.world[0][0],-1);near(offset.constraint_offset(0)[2],0);Document pointOffset;pointOffset.initialize({a,b,c,driver});pointOffset.command({{"op","constraintCreate"},{"source",3},{"joint",0},{"type","point"}});pointOffset.command({{"op","constraintOffset"},{"index",0},{"value",{1,2,3}}});near(pointOffset.world[0][12],1);near(pointOffset.world[0][13],5);near(pointOffset.world[0][14],3);
  std::cout<<"PASS character Spec: two-bone/pole/FK/length/clamp, descendant skin transforms, point/orient/offset/cycle atomicity, layer base/weight/mute/override/key playback, v1/v2 reopen/undo\n";
}

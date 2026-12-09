#include "../core/engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
  Engine e;Joint root{"Root"},child{"Child"};root.bind=trs({2,3,4,0,0,90,2,2,2});child.parent=0;child.bind[13]=1;
  e.document.initialize({root,child});auto &d=e.document;
  d.command({{"op","value"},{"joint",1},{"channel",3},{"value",25},{"frame",12}});
  d.command({{"op","key"},{"joint",1},{"channel",3}});
  auto initial=d.save();auto channels=initial["joints"];
  e.command({{"op","jointCreate"},{"parent",0},{"position",{4,5,6}},{"world",true}});
  assert(e.selected==2&&d.joints[2].parent==0);auto p=point(d.rest_world()[2],{0,0,0});for(int a=0;a<3;a++)assert(std::abs(p[a]-(4+a))<1e-4);
  assert(d.save()["joints"][0]==channels[0]&&d.save()["joints"][1]==channels[1]);
  auto created=d.save();e.command({{"op","undo"}});assert(d.save()==initial&&e.selected<2);e.command({{"op","redo"}});assert(d.save()==created);
  e.command({{"op","jointPosition"},{"joint",2},{"position",{1,2,3}}});assert(d.joints[2].bind[12]==1&&d.joints[2].bind[13]==2);
  assert(d.joints[1].channels[3].keys.size()==1);auto edited=d.save();Document reopened;reopened.initialize({root,child});reopened.load(edited);assert(reopened.save()==edited);
  e.command({{"op","jointCreate"},{"parent",-1},{"position",{0,0,0}}});assert(d.joints.back().parent==-1&&d.joints.back().name=="Joint_2");
  auto stable=d.history_state();try{e.command({{"op","jointCreate"},{"parent",999},{"position",{0,0,0}}});assert(false);}catch(...){}assert(d.history_state()==stable);
  e.command({{"op","poseValue"},{"joint",1},{"channel",0},{"value",.5}});stable=d.history_state();try{e.command({{"op","jointPosition"},{"joint",1},{"position",{0,0,0}}});assert(false);}catch(...){}assert(d.history_state()==stable);
  e.command({{"op","seek"},{"frame",d.frame}});
  d.joints[1].custom_inverse_bind=true;d.joints[1].inverse_bind=inverse(d.rest_world()[1]);auto skin=d.skin;
  e.command({{"op","jointPosition"},{"joint",0},{"position",{7,8,9}},{"world",true}});
  assert(d.joints[1].channels[3].keys.size()==1);auto rest=d.rest_world();auto m=multiply(rest[1],d.joints[1].inverse_bind);for(int a=0;a<16;a++)assert(std::abs(m[a]-identity()[a])<1e-4);
  auto invalid=d.save();invalid["rigSchema"][1]["parent"]=1;stable=d.history_state();try{d.command({{"op","load"},{"data",invalid}});assert(false);}catch(...){}assert(d.history_state()==stable);
  std::cout<<"Joint rest/local/world, preservation, atomic errors, Undo/Redo, roundtrip passed\n";
}

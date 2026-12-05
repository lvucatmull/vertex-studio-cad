#include "engine.hpp"
#include "graphics.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
void near(float a,float b){assert(std::abs(a-b)<.0002f);}
int main(){
 Engine e;Joint root,child;root.name="root";child.name="child";child.parent=0;child.bind[13]=2;
 e.document.initialize({root,child});
 e.command({{"op","poseValue"},{"joint",0},{"channel",5},{"value",90}});
 auto initial=e.document.world;
 e.command({{"op","beginDrag"}});
 Json drag={{"op","drag"},{"joint",1},{"axis",0},{"tool","Move"},{"world",true},{"snap",.25},{"amount",.37}};
 e.command(drag);near(e.document.world[1][12]-initial[1][12],.25);near(e.document.world[1][13],initial[1][13]);
 drag["amount"]=-.63;e.command(drag);near(e.document.world[1][12]-initial[1][12],-.75);
 assert(e.document.world[0]==initial[0]);assert(e.document.past.size()==1);
 e.command({{"op","endDrag"}});e.command({{"op","undo"}});assert(e.document.world==initial);
 e.command({{"op","beginDrag"}});drag["tool"]="Rotate";drag["snap"]=15;drag["amount"]=37;e.command(drag);
 auto r=evaluated_rig(e.document)[1];near(r.axes[1][2],0);near(r.axes[2][1],-std::sin(30*.01745329252f));
 e.command({{"op","cancelDrag"}});assert(e.document.world==initial);
 e.command({{"op","poseValue"},{"joint",1},{"channel",0},{"value",.4}});
 e.command({{"op","poseValue"},{"joint",1},{"channel",5},{"value",27}});
 auto before=e.document.history_state();auto count=e.document.past.size();
 auto selection=Json::array({{{"joint",1},{"channel",5}},{{"joint",1},{"channel",4}}});
 e.command({{"op","selectedKeys"},{"channels",selection}});
 assert(e.document.curve(1,5).keys.size()==1);near(e.document.curve(1,5).keys[0].value,27);
 assert(e.document.curve(1,4).keys.size()==1);assert(e.document.curve(1,0).keys.empty());
 assert(e.document.draft.count({1,0}));assert(!e.document.draft.count({1,5}));assert(e.document.past.size()==count+1);
 e.command({{"op","undo"}});assert(e.document.history_state()==before);
 auto invalid=selection;invalid.push_back({{"joint",999},{"channel",0}});
 try{e.command({{"op","selectedKeys"},{"channels",invalid}});assert(false);}catch(const std::exception&){}
 assert(e.document.history_state()==before);assert(e.document.past.size()==count);
 ViewCamera camera({.7,.3,8},{0,0,0},0,0,800,600);
 auto drawing=rig_drawing(e.document,camera,1,1,true);auto p=evaluated_rig(e.document)[1].position;p[0]+=e.document.camera[2]*.12f;
 near(drawing.axes[1][0][0],camera.project(p)[0]);
 // Every world axis remains orthogonal to a rotated parent; negative and positive snap are relative.
 for(int axis=0;axis<3;axis++){
   auto start=e.document.world;e.command({{"op","beginDrag"}});
   e.command({{"op","drag"},{"joint",1},{"axis",axis},{"tool","Move"},{"world",true},{"snap",.25},{"amount",-.63}});
   for(int c=0;c<3;c++)near(e.document.world[1][12+c]-start[1][12+c],c==axis?-.75f:0.f);
   assert(e.document.world[0]==start[0]);e.command({{"op","cancelDrag"}});assert(e.document.world==start);
 }
 // A nonuniform parent is safe for world translation but cannot represent arbitrary world rotations as TRS.
 e.command({{"op","poseValue"},{"joint",0},{"channel",6},{"value",2}});
 auto nonuniform=e.document.history_state();e.command({{"op","beginDrag"}});
 drag["tool"]="Rotate";drag["snap"]=15;
 try{e.command(drag);assert(false);}catch(const std::exception&){}
 assert(e.document.history_state()==nonuniform);e.command({{"op","cancelDrag"}});
 e.command({{"op","beginDrag"}});drag["tool"]="Move";drag["snap"]=-1;
 try{e.command(drag);assert(false);}catch(const std::exception&){}
 assert(e.document.history_state()==nonuniform);e.command({{"op","cancelDrag"}});
 std::cout<<"Panel Spec: world/local, snap, transactions, selective keys, projection passed\n";
}

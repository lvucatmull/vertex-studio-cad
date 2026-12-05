#include "document.hpp"
#include "graphics.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
 Document d;Joint j;j.name="root";d.initialize({j});d.end=288;
 auto legacy=d.save();assert(!legacy.contains("cameras"));
 d.command({{"op","createCamera"},{"name","Master"},{"pose",{0,2,20,0,0,0,35}}});
 d.command({{"op","renderCamera"},{"camera",0}});d.command({{"op","cameraKey"},{"camera",0}});
 d.command({{"op","seek"},{"frame",288}});
 d.command({{"op","cameraValue"},{"camera",0},{"channel",0},{"value",2}});
 d.command({{"op","cameraValue"},{"camera",0},{"channel",6},{"value",55}});
 d.command({{"op","cameraKey"},{"camera",0}});
 auto p=camera_pose(d.cameras[0],144.5f);assert(std::abs(p[0]-1)<.0001);assert(std::abs(p[6]-45)<.0001);
 assert(camera_pose(d.cameras[0],1)[0]==0);assert(camera_pose(d.cameras[0],288)[6]==55);
 ViewCamera output(p,0,0,1280,720),gate(p,100,50,640,360);
 for(Vector3 point:std::vector<Vector3>{{0,0,0},{2,4,1},{-4,1,-2}}){auto a=output.project(point),b=gate.project(point);assert(std::abs(a[0]/2+100-b[0])<.001);assert(std::abs(a[1]/2+50-b[1])<.001);}
 ViewCamera front(CameraPose{0,0,10,0,0,0,35},0,0,1280,720),tele(CameraPose{0,0,10,0,0,0,70},0,0,1280,720);
 assert(std::abs((tele.project({1,0,0})[0]-640)-2*(front.project({1,0,0})[0]-640))<.001);
 ViewCamera turn(CameraPose{10,0,0,0,90,0,35},0,0,1280,720);assert(std::abs(turn.project({0,0,0})[0]-640)<.001);
 auto saved=d.save();d.command({{"op","cameraValue"},{"camera",0},{"channel",6},{"value",70}});d.command({{"op","undo"}});assert(d.save()==saved);
 d.load(saved);assert(d.save()==saved);d.load(legacy);assert(d.cameras.empty()&&d.render_camera==-1);
 d.load(saved);auto before=d.save();try{d.command({{"op","cameraValue"},{"camera",0},{"channel",6},{"value",0}});assert(false);}catch(...){}assert(d.save()==before);
 auto broken=saved;broken["renderCamera"]=5;try{d.load(broken);assert(false);}catch(...){}assert(d.save()==before);
 broken=saved;broken["cameras"][0]["channels"][0]["keys"][1]["frame"]=1;try{d.load(broken);assert(false);}catch(...){}assert(d.save()==before);
 std::cout<<"Camera: endpoints, midpoint XYZ/lens, gate/export, undo, roundtrip, legacy and atomic validation passed\n";
}

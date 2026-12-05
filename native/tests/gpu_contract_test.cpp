#include "../core/raytrace.hpp"
#include "../core/rendering.hpp"
#include <fstream>
#include <cassert>
using namespace studio;
int main(int argc,char**argv){
 std::vector<float> p{-1,0,-1,1,0,-1,0,0,1,-1,1,-1,1,1,-1,0,1,1},n;
 for(int i=0;i<6;i++)n.insert(n.end(),{0,1,0});std::vector<unsigned> ids{0,1,2,3,4,5};
 std::vector<std::array<float,2>> uv{{0,0},{.9f,0},{.5f,.9f},{0,0},{.9f,0},{.5f,.9f}};
 ViewCamera camera(std::array<float,3>{0,.4f,5},Vector3{0,0,0},0,0,96,54);
 Json cases=Json::array();
 for(int variant=0;variant<9;variant++){
  auto settings=default_rendering(),lights=default_lights();RayOptions o{96,54,4,4,true};
  if(variant==1)settings["mode"]="Textured";
  if(variant==2){settings["mode"]="Textured";settings["texture"]="custom";settings["width"]=2;settings["height"]=2;settings["pixels"]="ff0000ff00ff00ff0000ffffffffffff";}
  if(variant==3)settings["ground"]=false;
  if(variant==4)settings["shadows"]=false;
  if(variant==5)o.reflections=false;
  if(variant==6){lights[0]["type"]="point";lights[0]["vector"]={2,3,2};auto disabled=lights[0];disabled["enabled"]=false;lights.push_back(disabled);}
  if(variant==7)o.samples=o.shadow_samples=1;
  if(variant==8)o.samples=o.shadow_samples=16;
  auto packet=ray_packet(camera,p,n,ids,settings,lights,-.5f,o,uv);
  auto cpu=raytrace(camera,p,n,ids,settings,lights,-.5f,o,uv);
  assert(packet.faces.size()==64&&packet.nodes.size()==12&&packet.parameters.size()==64);
  cases.push_back({{"variant",variant},{"faces",packet.faces},{"nodes",packet.nodes},{"parameters",packet.parameters},{"lights",packet.lights},{"texture",packet.texture},{"rgba",cpu.rgba}});
 }
 if(argc>1)std::ofstream(argv[1])<<cases.dump();
}

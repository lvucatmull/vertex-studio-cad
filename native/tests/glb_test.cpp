#include "../core/glb.hpp"
#include "../core/engine.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace studio;
static void check_bake(Document d){
 std::vector<float>p{0,0,0,1,0,0,0,1,0},n{0,0,1,0,0,1,0,0,1};std::vector<unsigned>ix{0,1,2};std::vector<std::array<int,4>>owners(3,{1,-1,-1,-1});std::vector<std::array<float,4>>weights(3,{1,0,0,0});auto bytes=export_glb(d,{p,n,ix,owners,weights,{}});uint32_t size;std::memcpy(&size,bytes.data()+12,4);auto j=Json::parse(bytes.begin()+20,bytes.begin()+20+size);auto bin=bytes.data()+28+size;
 auto sample=[&](int accessor,int f){auto a=j["accessors"][accessor];size_t offset=j["bufferViews"][a["bufferView"].get<int>()]["byteOffset"];int width=a["type"]=="VEC4"?4:3;std::vector<float>v(width);std::memcpy(v.data(),bin+offset+f*width*4,width*4);return v;};
 for(int f=1;f<=d.end;f++){d.frame=f;d.evaluate_scene();std::vector<Matrix>local(d.joints.size(),identity()),world(d.joints.size());for(auto &ch:j["animations"][0]["channels"]){int node=ch["target"]["node"];if(node>=int(local.size()))continue;auto v=sample(j["animations"][0]["samplers"][ch["sampler"].get<int>()]["output"],f-1);std::string path=ch["target"]["path"];if(path=="translation")for(int a=0;a<3;a++)local[node][12+a]=v[a];if(path=="rotation"){float x=v[0],y=v[1],z=v[2],w=v[3];auto &m=local[node];m[0]=1-2*(y*y+z*z);m[1]=2*(x*y+z*w);m[2]=2*(x*z-y*w);m[4]=2*(x*y-z*w);m[5]=1-2*(x*x+z*z);m[6]=2*(y*z+x*w);m[8]=2*(x*z+y*w);m[9]=2*(y*z-x*w);m[10]=1-2*(x*x+y*y);}if(path=="scale")for(int a=0;a<3;a++)for(int r=0;r<3;r++)local[node][a*4+r]*=v[a];}
 for(size_t i=0;i<local.size();i++){int parent=d.joints[i].parent;world[i]=parent<0?local[i]:multiply(world[parent],local[i]);for(int a=0;a<16;a++)assert(std::abs(world[i][a]-d.world[i][a])<.0001f);}}
}
int main(){
 Document d;d.initialize({Joint{"Root"},Joint{"Child",0}});d.end=3;d.fps=30;d.joints[0].channels[0].keys={{1,0},{3,2}};d.frame=2;d.evaluate_scene();
 std::vector<float>p{0,0,0,1,0,0,0,1,0},n{0,0,1,0,0,1,0,0,1};std::vector<unsigned>ix{0,1,2};std::vector<std::array<int,4>>owners(3,{1,-1,-1,-1});std::vector<std::array<float,4>>weights(3,{1,0,0,0});
 auto before=d.save();auto world=d.world;auto bytes=export_glb(d,{p,n,ix,owners,weights,{}});assert(d.save()==before&&d.world==world);assert(bytes[0]=='g'&&bytes[1]=='l');uint32_t size;std::memcpy(&size,bytes.data()+8,4);assert(size==bytes.size());std::memcpy(&size,bytes.data()+12,4);auto j=Json::parse(bytes.begin()+20,bytes.begin()+20+size);assert(j["asset"]["version"]=="2.0");assert(!j.contains("cameras"));assert(j["skins"][0]["joints"].size()==2);assert(j["nodes"][0]["children"][0]==1);assert(j["animations"][0]["channels"].size()==6);assert(j["scenes"][0]["extras"]["fps"]==30);assert(j["accessors"][j["animations"][0]["samplers"][0]["input"].get<int>()]["count"]==4);
 check_bake(d);
 Engine e;Joint a,b,c,driver;a.name="root";b.name="elbow";c.name="tip";driver.name="prop";b.parent=0;c.parent=1;b.bind[12]=c.bind[12]=1;driver.bind[13]=3;e.document.initialize({a,b,c,driver});e.document.end=24;
 e.command({{"op","ikCreate"},{"tip",2}});e.command({{"op","ikSet"},{"index",0},{"target",{1,1,0}},{"pole",{0,0,1}}});e.command({{"op","ikKey"},{"index",0}});e.command({{"op","seek"},{"frame",24}});e.command({{"op","ikSet"},{"index",0},{"target",{1,-1,0}}});check_bake(e.document);
 e.command({{"op","ikSet"},{"index",0},{"enabled",false}});e.command({{"op","constraintCreate"},{"source",3},{"joint",0},{"type","point"}});e.command({{"op","layerCreate"}});e.command({{"op","value"},{"joint",3},{"channel",1},{"value",.5f}});e.command({{"op","poseKey"}});check_bake(e.document);
 weights[0][0]=0;try{export_glb(d,{p,n,ix,owners,weights,{}});assert(false);}catch(const std::runtime_error&){}weights[0][0]=1;
 d.joints[1].bind[4]=.5;try{export_glb(d,{p,n,ix,owners,weights,{}});assert(false);}catch(const std::runtime_error&){}
 std::cout<<"PASS GLB container, embedded skin, hierarchy, timing, snapshot isolation, bad weights and shear rejection\n";
}

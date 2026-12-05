#include "../core/raytrace.hpp"
#include "../core/rendering.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
 std::vector<float> p{-1,0,-1,1,0,-1,0,0,1,-1,1,-1,1,1,-1,0,1,1},n;for(int i=0;i<6;i++)n.insert(n.end(),{0,1,0});std::vector<unsigned> ids{0,1,2,3,4,5};
 RayScene scene(p,n,ids);RayHit h;assert(scene.intersect({{0,3,0},{0,-1,0}},h));assert(h.triangle==1&&std::abs(h.distance-2)<1e-5);assert(h.normal[1]>.999f);
 RayHit miss;assert(!scene.intersect({{3,3,0},{0,-1,0}},miss));RayHit finite;finite.distance=1;assert(!scene.intersect({{0,3,0},{0,-1,0}},finite,true));
 // A reflected ray reaches a surface hidden from a downward primary ray.
 RayHit reflected;assert(scene.intersect({{0,-.5f,0},{0,1,0}},reflected));assert(reflected.triangle==0);
 for(int i=0;i<6;i++)p[i*3]+=5;RayScene moved(p,n,ids);RayHit old;assert(!moved.intersect({{0,3,0},{0,-1,0}},old));RayHit now;assert(moved.intersect({{5,3,0},{0,-1,0}},now));
 ViewCamera camera(std::array<float,3>{0,.4f,5},Vector3{5,0,0},0,0,96,54);auto settings=default_rendering(),lights=default_lights();RayOptions o{96,54,4,4,true};
 auto a=raytrace(camera,p,n,ids,settings,lights,-.5f,o),b=raytrace(camera,p,n,ids,settings,lights,-.5f,o);assert(a.rgba==b.rgba);assert(a.rgba.size()==96*54*4);
 settings["shadows"]=false;auto noShadow=raytrace(camera,p,n,ids,settings,lights,-.5f,o);assert(a.rgba!=noShadow.rgba);
 settings["shadows"]=true;o.reflections=false;auto noReflection=raytrace(camera,p,n,ids,settings,lights,-.5f,o);assert(a.rgba!=noReflection.rgba);
 settings["mode"]="Textured";auto textured=raytrace(camera,p,n,ids,settings,lights,-.5f,o);assert(textured.rgba!=noReflection.rgba);
 settings["ground"]=false;auto empty=raytrace(camera,{},{},{},settings,lights,-.5f,o);for(size_t i=0;i<empty.rgba.size();i+=4){assert(empty.rgba[i]==24&&empty.rgba[i+1]==30&&empty.rgba[i+2]==38&&empty.rgba[i+3]==255);}
 auto packet=ray_packet(camera,p,n,ids,settings,lights,-.5f,o,{});
 assert(packet.faces.size()==ids.size()/3*32);assert(packet.nodes.size()%12==0);assert(packet.parameters.size()==64);
 assert(packet.parameters[16]==96&&packet.parameters[17]==54&&packet.parameters[18]==4&&packet.parameters[19]==4);
 assert(packet.parameters[24]==1&&packet.parameters[27]==0);assert(packet.parameters[28]==1);assert(packet.texture.size()==4096);
 assert(packet.faces[0]==p[ids[0]*3]);assert(packet.faces[30]==0);assert(packet.nodes[8]==-1);
 for(int i=0;i<16;i++){auto sample=ray_sample(4,i);assert(packet.parameters[32+i*2]==sample[0]&&packet.parameters[33+i*2]==sample[1]);}
 assert((ray_sample(1,0)==std::array<float,2>{.5f,.5f}));
 auto studioSettings=default_rendering();studioSettings["ground"]=false;studioSettings["backgroundColor"]={.52f,.62f,.78f};studioSettings["groundColor"]={.62f,.67f,.80f};studioSettings["groundReflection"]=0.f;studioSettings["surfaceRanges"]=Json::array({{{"firstTriangle",0},{"lastTriangle",1},{"color",{.1f,.2f,.3f}}}});validate_rendering(studioSettings,lights);auto studioImage=raytrace(camera,{},{},{},studioSettings,lights,-.5f,o);assert(studioImage.rgba[0]==133&&studioImage.rgba[1]==158&&studioImage.rgba[2]==199);
 for(const char* field:{"backgroundColor","groundColor"}){auto bad=studioSettings;bad[field]={0,0,2};bool caught=false;try{validate_rendering(bad,lights);}catch(...){caught=true;}assert(caught);}
 auto badRange=studioSettings;badRange["surfaceRanges"][0]["lastTriangle"]=-1;bool rangeRejected=false;try{validate_rendering(badRange,lights);}catch(...){rangeRejected=true;}assert(rangeRejected);
 auto invalid=default_rendering();invalid["engine"]="FakeGPU";bool rejected=false;try{validate_rendering(invalid,lights);}catch(...){rejected=true;}assert(rejected);
 std::cout<<"PASS CPU rays: closest hit, miss, finite shadow segment, reflected hit, moving snapshot, deterministic image, shadow/reflection contribution, settings validation\n";
}

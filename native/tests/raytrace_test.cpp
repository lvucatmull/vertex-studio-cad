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
 auto invalid=default_rendering();invalid["engine"]="FakeGPU";bool rejected=false;try{validate_rendering(invalid,lights);}catch(...){rejected=true;}assert(rejected);
 std::cout<<"PASS CPU rays: closest hit, miss, finite shadow segment, reflected hit, moving snapshot, deterministic image, shadow/reflection contribution, settings validation\n";
}

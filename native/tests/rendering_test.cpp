#include "../core/rendering.hpp"
#include "../core/engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
  auto settings=default_rendering(),lights=default_lights();validate_rendering(settings,lights);
  auto checker=texture_pixels(settings);settings["texture"]="fabric";assert(texture_pixels(settings).rgba!=checker.rgba);
  settings.update({{"texture","custom"},{"width",1},{"height",1},{"pixels","ff0000ff"}});validate_rendering(settings,lights);assert(texture_pixels(settings).rgba==std::vector<unsigned char>({255,0,0,255}));
  auto invalid=settings;invalid["pixels"]="zz0000ff";try{validate_rendering(invalid,lights);assert(false);}catch(const std::exception&){}
  Engine e;Joint j;j.name="root";j.bind=identity();e.document.initialize({j});auto base=e.document.save();e.command({{"op","renderSettings"},{"settings",settings}});auto custom=e.document.save();e.command({{"op","undo"}});assert(e.document.save()==base);e.command({{"op","redo"}});assert(e.document.save()==custom);e.document.load(custom);assert(e.document.save()==custom);
  auto legacy=base;legacy.erase("rendering");legacy.erase("lights");e.document.load(legacy);assert(e.document.rendering==default_rendering());
  auto one=light_color(settings,lights,{0,0,0},{0,1,0});auto off=lights;off[0]["enabled"]=false;auto dark=light_color(settings,off,{0,0,0},{0,1,0});assert(one[0]>dark[0]);lights.push_back(lights[0]);assert(light_color(settings,lights,{0,0,0},{0,1,0})[0]>=one[0]);
  auto red=default_lights();red[0]["color"]={1,0,0};auto colored=light_color(settings,red,{0,0,0},{0,1,0});assert(colored[0]>colored[1]&&colored[1]==dark[1]);red[0]["intensity"]=0;assert(light_color(settings,red,{0,0,0},{0,1,0})==dark);
  e.command({{"op","lights"},{"lights",Json::array()}});assert(e.document.lights.empty());e.command({{"op","undo"}});assert(e.document.lights==default_lights());
  auto previous=e.state();auto zero=default_lights();zero[0]["vector"]={0,0,0};try{e.command({{"op","lights"},{"lights",zero}});assert(false);}catch(const std::exception&){}assert(e.state()==previous);
  std::vector<float> p{-1,1,-1,1,1,-1,0,1,1};ShadowScene scene(p,{0,1,2});assert(scene.occluded({0,0,0},{0,1,0},10));assert(!scene.occluded({3,0,0},{0,1,0},10));assert(!scene.occluded({0,0,0},{0,1,0},.5));
  lights=default_lights();lights[0]["vector"]={0,-1,0};assert(light_color(settings,lights,{0,0,0},{0,1,0},&scene)==dark);
  lights[0]["vector"]={-4,-1,0};assert(light_color(settings,lights,{0,0,0},{0,1,0},&scene)[0]>dark[0]);
  lights[0]["type"]="point";lights[0]["vector"]={0,3,0};assert(light_color(settings,lights,{0,0,0},{0,1,0},&scene)==dark);lights[0]["vector"]={0,.5,0};assert(light_color(settings,lights,{0,0,0},{0,1,0},&scene)[0]>dark[0]);
  std::cout<<"PASS rendering: embedded textures, legacy/undo/save, multiple colored lights, BVH mesh/ground visibility, directional and finite point rays\n";
}

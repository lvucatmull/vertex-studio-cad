#include "../assets/asset_data.hpp"
#include "../core/raytrace.hpp"
#include <fstream>
#include <cassert>
#include <iostream>
using namespace studio;
std::vector<unsigned char> bytes(const std::string &file){std::ifstream f(file,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(){
 const std::string fixtures=STUDIO_IMPORT_FIXTURES;
 auto mesh=parse_static_glb(bytes(fixtures+"/import-cube.glb"),"import-cube.glb");assert(mesh["positions"].size()==108&&mesh["indices"].size()==36);assert(std::abs(mesh["pivot"][1].get<float>()-2.95f)<.001f);
 for(auto f:{"broken.glb","unsupported-skin.glb"}){try{parse_static_glb(bytes(fixtures+"/"+f),f);assert(false);}catch(const std::exception &e){std::cout<<f<<": "<<e.what()<<"\n";}}
 AssetData asset;asset.load(std::string(STUDIO_IMPORT_ASSETS)+"/lamp-stage-rigged.glb");Engine engine;auto &d=engine.document;d.initialize(asset.joints);d.model="lamp-stage-rigged";d.vertex_count=asset.rest.size()/3;size_t vertices=asset.owners.size(),triangles=asset.indices.size()/3;
 engine.command({{"op","importModel"},{"mesh",mesh}});asset.pose(d);assert(asset.owners.size()==vertices+36&&asset.indices.size()/3==triangles+12&&asset.import_ranges.size()==1);
 auto before=asset.positions;int joint=d.joints.size()-1;engine.command({{"op","poseValue"},{"joint",joint},{"channel",0},{"value",2}});asset.pose(d);for(size_t v=vertices;v<asset.owners.size();v++)assert(std::abs(asset.positions[v*3]-before[v*3]-2)<.001f);
 engine.command({{"op","seek"},{"frame",1}});engine.command({{"op","undo"}});asset.pose(d);assert(asset.owners.size()==vertices);engine.command({{"op","redo"}});asset.pose(d);assert(asset.owners.size()==vertices+36);
 auto settings=d.rendering;settings["surfaceRanges"]=asset.import_ranges;settings["ground"]=false;
 ViewCamera camera({0,0,3},{0,2.95f,1},0,0,64,64);RayOptions options{64,64,1,1,false};
 auto packet=ray_packet(camera,asset.positions,asset.posed_normals,asset.indices,settings,d.lights,0,options,asset.uv);assert(packet.faces.size()==asset.indices.size()/3*32);
 auto image=raytrace(camera,asset.positions,asset.posed_normals,asset.indices,settings,d.lights,0,options,asset.uv);int red=0;for(size_t i=0;i<image.rgba.size();i+=4)if(image.rgba[i]>50&&image.rgba[i]>image.rgba[i+1]*2&&image.rgba[i]>image.rgba[i+2]*2)red++;assert(red>100);
 std::cout<<"PASS actual GLB parse, static node transform/material, embedded geometry, rigid selection transform and structural undo/redo\n";
}

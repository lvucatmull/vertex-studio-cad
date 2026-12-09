#include "../assets/asset_data.hpp"
#include "../core/raytrace.hpp"
#include <fstream>
#include <cassert>
#include <iostream>
#include <filesystem>
#include <chrono>
#include "../core/glb.hpp"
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

 // External rig import: preserve existing shot, all transforms, weights and IBM.
 auto human=parse_static_glb(bytes(std::string(STUDIO_IMPORT_ASSETS)+"/portfolio-human-rigged.glb"),"human.glb",24,true);assert(human.contains("rig"));
 auto character=parse_static_glb(bytes(fixtures+"/weighted-character.glb"),"weighted-character.glb",24);
 for(auto variant:{"step","cubic","rotation"}){
  std::string kind=variant;auto source=parse_static_glb(bytes(fixtures+"/weighted-"+kind+".glb"),kind+".glb",24);Engine e;e.document.initialize({Joint{"Empty"}});AssetData a;a.joints=e.document.joints;a.base_joint_count=1;e.command({{"op","importModel"},{"mesh",source}});
  for(int f=1;f<=25;f++){e.command({{"op","seek"},{"frame",f}});a.pose(e.document);float u=float(f-1)/24;if(kind=="rotation"){assert(std::abs(a.positions[6]-(1+std::cos(u*1.5707963268f)))<2e-5);assert(std::abs(a.positions[7]-(1+std::sin(u*1.5707963268f)))<2e-5);}else {float v=kind=="step"?(f==25?1:0):u*u*(3-2*u);assert(std::abs(a.positions[7]-1-v)<1e-5);}}
 }
 auto multi=bytes(fixtures+"/weighted-multiclip.glb");auto clips=inspect_glb_clips(multi);assert(clips.size()==2&&clips[0]["name"]=="Reach"&&clips[1]["name"]=="Turn"&&clips[0]["duration"]==1&&clips[1]["duration"]==2);
 auto duplicates=inspect_glb_clips(bytes(fixtures+"/weighted-duplicate-clips.glb"));assert(duplicates.size()==3&&duplicates[0]["name"]==duplicates[1]["name"]&&duplicates[2]["name"]=="");
 for(int badIndex:{-1,2}){try{parse_static_glb(multi,"multi.glb",24,false,badIndex);assert(false);}catch(const std::exception&){}}
 for(int choice=0;choice<2;choice++){
  auto selected=parse_static_glb(multi,"multi.glb",24,false,choice);assert(selected["sourceClipIndex"]==choice&&selected["animationEnd"]==(choice?49:25));
  Engine e;e.document.initialize({Joint{"Empty"}});AssetData a;a.joints=e.document.joints;a.base_joint_count=1;auto original=e.document.save();
  if(choice==1){e.document.end=25;auto shortShot=e.document.save();auto history=e.document.past.size();try{e.command({{"op","importModel"},{"mesh",selected}});assert(false);}catch(const std::exception&){}assert(e.document.save()==shortShot&&e.document.past.size()==history);e.document.end=96;}
  e.command({{"op","poseValue"},{"joint",0},{"channel",0},{"value",.2}});auto draft=e.document.save();try{e.command({{"op","importModel"},{"mesh",selected}});assert(false);}catch(const std::exception&){}assert(e.document.save()==draft);e.command({{"op","seek"},{"frame",1}});
  e.command({{"op","importModel"},{"mesh",selected}});e.document.load(e.document.save());e.command({{"op","seek"},{"frame",choice?49:25}});a.pose(e.document);
  assert(std::abs(a.positions[7]-2)<2e-5);assert(std::abs(a.positions[6]-(choice?1:2))<2e-5);
  if(const char *dir=std::getenv("STUDIO_LAUNCH_PROOF")){std::filesystem::create_directories(dir);auto out=export_glb(e.document,{a.rest,a.normals,a.indices,a.owners,a.weights,a.colors});std::ofstream f(std::string(dir)+"/multiclip-"+std::to_string(choice)+".glb",std::ios::binary);f.write(reinterpret_cast<const char*>(out.data()),out.size());std::ofstream project(std::string(dir)+"/multiclip-"+std::to_string(choice)+".animation.json");project<<e.document.save().dump(2);}
 }
 auto stable=d.save();int offset=d.joints.size();engine.command({{"op","importModel"},{"mesh",character}});asset.pose(d);
 assert(d.joints.size()==size_t(offset+5));assert(d.end==stable["end"]&&d.fps==stable["fps"]);size_t first=asset.owners.size()-3;
 for(int f=1;f<=25;f++){engine.command({{"op","seek"},{"frame",f}});asset.pose(d);float u=float(f-1)/24;
  for(int v=0;v<3;v++){assert(std::abs(asset.positions[(first+v)*3]-(v==1?3:2))<1e-5);float expected=(v==2?1:0)+u*(v==0?0:v==1?.5f:1);assert(std::abs(asset.positions[(first+v)*3+1]-expected)<1e-5);}
 }
 auto saved=d.save();assert(saved["imports"].back()["sourceClip"]=="Reach");d.load(saved);asset.pose(d);assert(std::abs(asset.positions[(first+2)*3+1]-2)<1e-5);
 // Editing imported channels survives save/reopen and re-export.
 engine.command({{"op","value"},{"joint",offset+3},{"channel",0},{"frame",25},{"value",.25}});d.load(d.save());asset.pose(d);
 assert(std::abs(asset.positions[(first+2)*3]-2.25f)<1e-5);
 auto out=export_glb(d,{asset.rest,asset.normals,asset.indices,asset.owners,asset.weights,asset.colors});assert(out.size()>100);
 if(const char *dir=std::getenv("STUDIO_LAUNCH_PROOF")){std::filesystem::create_directories(dir);std::ofstream file(std::string(dir)+"/weighted-roundtrip.glb",std::ios::binary);file.write(reinterpret_cast<const char*>(out.data()),out.size());std::ofstream project(std::string(dir)+"/weighted.animation.json");project<<d.save().dump(2);
 Engine isolated;isolated.document.initialize({Joint{"Empty"}});AssetData meshAsset;meshAsset.joints=isolated.document.joints;meshAsset.base_joint_count=1;isolated.command({{"op","importModel"},{"mesh",character}});meshAsset.pose(isolated.document);auto pure=export_glb(isolated.document,{meshAsset.rest,meshAsset.normals,meshAsset.indices,meshAsset.owners,meshAsset.weights,meshAsset.colors});std::ofstream pureFile(std::string(dir)+"/weighted-isolated.glb",std::ios::binary);pureFile.write(reinterpret_cast<const char*>(pure.data()),pure.size());
 Engine humanEngine;humanEngine.document.initialize({Joint{"Empty"}});humanEngine.document.end=288;AssetData humanAsset;humanAsset.joints=humanEngine.document.joints;humanAsset.base_joint_count=1;humanEngine.command({{"op","importModel"},{"mesh",human}});humanAsset.pose(humanEngine.document);auto humanGlb=export_glb(humanEngine.document,{humanAsset.rest,humanAsset.normals,humanAsset.indices,humanAsset.owners,humanAsset.weights,humanAsset.colors});std::ofstream humanFile(std::string(dir)+"/human-isolated.glb",std::ios::binary);humanFile.write(reinterpret_cast<const char*>(humanGlb.data()),humanGlb.size());
 auto elapsed=[](auto start){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};std::vector<double> times;for(int i=0;i<100;i++){auto start=std::chrono::steady_clock::now();humanEngine.document.review_pose(48);humanEngine.document.review_pose(56);times.push_back(elapsed(start));}std::sort(times.begin(),times.end());std::ofstream perf(std::string(dir)+"/performance.json");perf<<Json({{"scope","Core unoptimized CMake, humanoid, two skeleton poses; no draw/GPU/import time"},{"iterations",100},{"joints",humanEngine.document.joints.size()},{"vertices",humanAsset.owners.size()},{"p50Milliseconds",times[50]},{"p95Milliseconds",times[95]}}).dump(2);

}
 engine.command({{"op","undo"}});engine.command({{"op","undo"}});assert(d.imports.size()==stable.value("imports",Json::array()).size());engine.command({{"op","redo"}});asset.pose(d);assert(d.joints.size()==size_t(offset+5));
 auto beforeBad=d.save();auto bad=character;bad["weights"][0][0]=-1;try{engine.command({{"op","importModel"},{"mesh",bad}});assert(false);}catch(const std::exception&){}assert(d.save()==beforeBad);
 // Custom joints may precede future imports without shifting existing skin owners.
 Engine added;AssetData addedAsset;addedAsset.load(std::string(STUDIO_IMPORT_ASSETS)+"/lamp-stage-rigged.glb");added.document.initialize(addedAsset.joints);added.document.model="lamp-stage-rigged";added.document.vertex_count=addedAsset.rest.size()/3;
 auto originalOwners=addedAsset.owners;size_t baseCount=added.document.joints.size();
 added.command({{"op","jointCreate"},{"parent",-1},{"position",{1,2,3}}});
 added.command({{"op","importModel"},{"mesh",mesh}});addedAsset.pose(added.document);
 assert(addedAsset.owners[originalOwners.size()][0]==int(baseCount+1));
 for(size_t i=0;i<originalOwners.size();i++)assert(addedAsset.owners[i]==originalOwners[i]);
 auto rigSave=added.document.save();added.document.load(rigSave);addedAsset.pose(added.document);assert(added.document.save()==rigSave);
 added.command({{"op","undo"}});addedAsset.pose(added.document);assert(addedAsset.owners.size()==originalOwners.size());added.command({{"op","redo"}});addedAsset.pose(added.document);assert(addedAsset.owners.back()[0]==int(baseCount+1));
 auto rigGlb=export_glb(added.document,{addedAsset.rest,addedAsset.normals,addedAsset.indices,addedAsset.owners,addedAsset.weights,addedAsset.colors});assert(rigGlb.size()>100);
 std::cout<<"PASS actual GLB parse, static node transform/material, embedded geometry, rigid selection transform and structural undo/redo\n";
}

#include "../assets/asset_data.hpp"
#include "../core/glb.hpp"
#include <fstream>
#include <filesystem>
#include <iostream>
using namespace studio;
int main(int argc,char**argv){
 if(argc!=4)return 2;std::string root=argv[1],shot=argv[2],out=argv[3];std::filesystem::create_directories(out);
 Json project;std::ifstream(shot)>>project;AssetData a;a.load(root+"/public/assets/meshes/"+project.at("model").get<std::string>()+".glb");Engine e;auto &d=e.document;d.initialize(a.joints);d.model=project.at("model").get<std::string>();d.vertex_count=a.rest.size()/3;d.load(project);a.pose(d);
 for(int variant=0;variant<2;variant++){
  std::string name=variant?"lamp-prop":"lamp";
  if(variant){std::ifstream f(root+"/tests/fixtures/import/import-cube.glb",std::ios::binary);std::vector<unsigned char>b{std::istreambuf_iterator<char>(f),{}};e.command({{"op","importModel"},{"mesh",parse_static_glb(b,"Verification prop")}});int id=d.joints.size()-1;d.joints[id].channels[0].keys={{1,-1},{144,1},{288,-.5}};d.joints[id].channels[4].keys={{1,0},{288,180}};if(!d.cameras.empty()){d.cameras[0].channels[0].keys={{1,.35f},{144,.75f},{288,.35f}};d.cameras[0].channels[4].keys={{1,0},{144,2},{288,0}};}d.evaluate_scene();a.pose(d);}
  auto original=d.save();auto bytes=export_glb(d,{a.rest,a.normals,a.indices,a.owners,a.weights,a.colors});std::ofstream file(out+"/"+name+".glb",std::ios::binary);file.write((const char*)bytes.data(),bytes.size());file.close();std::ofstream(out+"/"+name+".animation.json")<<d.save().dump(2);
  Json expected={{"fps",d.fps},{"end",d.end},{"names",Json::array()},{"frames",Json::array()}};for(auto&joint:d.joints)expected["names"].push_back(joint.name);
  for(int f=1;f<=d.end;f++){d.frame=f;d.evaluate_scene();a.pose(d);Json row={{"frame",f},{"joints",Json::array()},{"cameras",Json::array()},{"probes",a.probes()},{"skins",d.skin}};for(auto&m:d.world)row["joints"].push_back(point(m,{0,0,0}));for(auto&c:d.cameras){auto p=camera_pose(c,f);row["cameras"].push_back(trs({p[0],p[1],p[2],p[3],p[4],p[5],1,1,1}));}if(f==1||f==126||f==142||f==147||f==166||f==205||f==288){std::vector<float>referenced;for(auto id:a.indices)for(int k=0;k<3;k++)referenced.push_back(a.positions[id*3+k]);row["positions"]=referenced;};expected["frames"].push_back(row);}
  std::ofstream(out+"/"+name+"-expected.json")<<expected.dump();d.load(original);a.pose(d);
 }
 std::cout<<out<<"\n";
}

#include "../native/assets/asset_data.hpp"
#include "../native/core/graphics.hpp"
#include <fstream>
#include <iostream>
using namespace studio;
int main(int argc,char **argv){
 if(argc!=4)return 2;AssetData asset;asset.load(argv[1]);std::ifstream f(argv[2]);Json shot;f>>shot;
 Engine e;e.document.initialize(asset.joints);e.document.model=shot.at("model");e.document.vertex_count=asset.rest.size()/3;e.document.load(shot);
 Json frames=Json::array();float minimum=1e9f;
 for(int frame=1;frame<=e.document.end;frame++){
  e.command({{"op","seek"},{"frame",frame}});asset.pose(e.document);ViewCamera c(camera_pose(e.document.cameras.at(e.document.render_camera),frame),0,0,1920,1080);
  std::array<float,4> bounds{1920,1080,0,0};float depth=1e9f;
  for(size_t v=0;v<asset.positions.size();v+=3){auto p=c.project({asset.positions[v],asset.positions[v+1],asset.positions[v+2]});bounds[0]=std::min(bounds[0],p[0]);bounds[1]=std::min(bounds[1],p[1]);bounds[2]=std::max(bounds[2],p[0]);bounds[3]=std::max(bounds[3],p[1]);depth=std::min(depth,p[2]);}
  float margin=std::min({bounds[0],bounds[1],1920-bounds[2],1080-bounds[3]});if(margin<54||depth<=0)throw std::runtime_error("Unsafe full-scene framing");minimum=std::min(minimum,margin);
  frames.push_back({{"sourceFrame",frame},{"allMeshBounds",bounds},{"marginPixels",margin},{"minimumDepth",depth},{"cameraPose",camera_pose(e.document.cameras.at(e.document.render_camera),frame)}});
 }
 Json proof={{"resolution",{1920,1080}},{"frames",frames},{"minimumAllMeshMarginPixels",minimum}};std::ofstream(argv[3])<<proof.dump(2);std::cout<<"PASS all "<<frames.size()<<" frames, every mesh vertex, minimum 1080p margin "<<minimum<<" px\n";
}

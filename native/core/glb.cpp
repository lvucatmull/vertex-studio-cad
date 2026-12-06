#include "glb.hpp"
#include <algorithm>
#include <cstring>
#include <limits>
namespace studio {
namespace {
struct TRS {std::array<float,3> t,s;std::array<float,4> q;};
TRS decompose(Matrix m){
  TRS p{{m[12],m[13],m[14]},{},{}};
  for(int c=0;c<3;c++){p.s[c]=std::hypot(m[c*4],m[c*4+1],m[c*4+2]);if(p.s[c]<1e-8f)throw std::runtime_error("GLB: singular evaluated transform");for(int r=0;r<3;r++)m[c*4+r]/=p.s[c];}
  for(int a=0;a<3;a++)for(int b=a+1;b<3;b++){float dot=0;for(int r=0;r<3;r++)dot+=m[a*4+r]*m[b*4+r];if(std::abs(dot)>1e-4f)throw std::runtime_error("GLB: evaluated shear cannot be represented by glTF TRS");}
  float det=m[0]*(m[5]*m[10]-m[9]*m[6])-m[4]*(m[1]*m[10]-m[9]*m[2])+m[8]*(m[1]*m[6]-m[5]*m[2]);
  if(det<0){p.s[0]*=-1;for(int r=0;r<3;r++)m[r]*=-1;}
  float trace=m[0]+m[5]+m[10];
  if(trace>0){float s=2*std::sqrt(trace+1);p.q={(m[6]-m[9])/s,(m[8]-m[2])/s,(m[1]-m[4])/s,s/4};}
  else {int i=m[5]>m[0]?1:0;if(m[10]>m[i*4+i])i=2;int j=(i+1)%3,k=(i+2)%3;float s=2*std::sqrt(1+m[i*4+i]-m[j*4+j]-m[k*4+k]);p.q[i]=s/4;p.q[j]=(m[j*4+i]+m[i*4+j])/s;p.q[k]=(m[k*4+i]+m[i*4+k])/s;p.q[3]=(m[j*4+k]-m[k*4+j])/s;}
  float n=0;for(float x:p.q)n+=x*x;for(float &x:p.q)x/=std::sqrt(n);return p;
}
struct Writer {
 Json j;std::vector<unsigned char> bin;
 int floats(const std::vector<float>&v,int width,const char*type,bool bounds=false){
   while(bin.size()%4)bin.push_back(0);size_t offset=bin.size();
   for(float f:v){if(!std::isfinite(f))throw std::runtime_error("GLB: nonfinite value");uint32_t u;std::memcpy(&u,&f,4);word(bin,u);}
   int view=j["bufferViews"].size();j["bufferViews"].push_back({{"buffer",0},{"byteOffset",offset},{"byteLength",v.size()*4}});
   Json a={{"bufferView",view},{"componentType",5126},{"count",v.size()/width},{"type",type}};
   if(bounds){std::vector<float>lo(width,std::numeric_limits<float>::max()),hi(width,-std::numeric_limits<float>::max());for(size_t i=0;i<v.size();i++){lo[i%width]=std::min(lo[i%width],v[i]);hi[i%width]=std::max(hi[i%width],v[i]);}a["min"]=lo;a["max"]=hi;}
   int id=j["accessors"].size();j["accessors"].push_back(a);return id;
 }
 int integers(const std::vector<unsigned>&v,int width,const char*type,int bytes){
   while(bin.size()%4)bin.push_back(0);size_t offset=bin.size();for(auto x:v){if(bytes==2&&x>65535)throw std::runtime_error("GLB: too many joints");for(int b=0;b<bytes;b++)bin.push_back((x>>(8*b))&255);}
   int view=j["bufferViews"].size();j["bufferViews"].push_back({{"buffer",0},{"byteOffset",offset},{"byteLength",v.size()*bytes}});int id=j["accessors"].size();j["accessors"].push_back({{"bufferView",view},{"componentType",bytes==2?5123:5125},{"count",v.size()/width},{"type",type}});return id;
 }
 static void word(std::vector<unsigned char>&v,uint32_t n){for(int i=0;i<4;i++)v.push_back((n>>(8*i))&255);}
};
}
std::vector<unsigned char> export_glb(Document d,const GlbMesh &m){
 if(d.end<1||d.end>2400||d.fps<1||d.fps>60||d.joints.empty())throw std::runtime_error("GLB: invalid scene timing or rig");
 size_t count=m.positions.size()/3;if(!count||m.indices.empty()||m.indices.size()%3||m.positions.size()!=count*3||m.normals.size()!=m.positions.size()||m.owners.size()!=count||m.weights.size()!=count)throw std::runtime_error("GLB: invalid mesh arena");
 Writer w;auto &j=w.j;j={{"asset",{{"version","2.0"},{"generator","Animation Studio Core"}}},{"scene",0},{"scenes",Json::array()},{"nodes",Json::array()},{"accessors",Json::array()},{"bufferViews",Json::array()}};
 Json roots=Json::array();std::vector<Matrix> rest(d.joints.size());std::vector<float>ibm;
 for(size_t i=0;i<d.joints.size();i++){auto &b=d.joints[i];if(b.parent>=int(i)||b.parent< -1)throw std::runtime_error("GLB: invalid hierarchy");rest[i]=b.parent<0?b.bind:multiply(rest[b.parent],b.bind);auto inv=b.custom_inverse_bind?b.inverse_bind:inverse(rest[i]);ibm.insert(ibm.end(),inv.begin(),inv.end());j["nodes"].push_back({{"name",b.name}});if(b.parent<0)roots.push_back(i);else j["nodes"][b.parent]["children"].push_back(i);}
 std::vector<float>pos(m.positions.begin(),m.positions.end()),normal(m.normals.begin(),m.normals.end()),weights,colors;std::vector<unsigned>owners,indices(m.indices.begin(),m.indices.end());
 for(auto &[v,delta]:d.vertex_offsets){if(v<0||size_t(v)>=count)throw std::runtime_error("GLB: vertex edit outside mesh");for(int a=0;a<3;a++)pos[v*3+a]+=delta[a];}
 for(size_t i=0;i<count;i++){float total=0;for(int a=0;a<4;a++){int id=m.owners[i][a];float weight=m.weights[i][a];if(weight<0||!std::isfinite(weight)||(weight>0&&(id<0||id>=int(d.joints.size()))))throw std::runtime_error("GLB: invalid skin weight");owners.push_back(weight==0?0:id);weights.push_back(weight);total+=weight;}if(std::abs(total-1)>1e-4f)throw std::runtime_error("GLB: unnormalized skin weights");auto c=i<m.colors.size()?m.colors[i]:std::array<float,3>{.57f,.70f,.76f};colors.insert(colors.end(),c.begin(),c.end());}
 for(auto id:indices)if(id>=count)throw std::runtime_error("GLB: invalid index");
 if(!d.vertex_offsets.empty()){
   std::fill(normal.begin(),normal.end(),0.f);
   for(size_t t=0;t+2<indices.size();t+=3){auto a=indices[t],b=indices[t+1],c=indices[t+2];std::array<float,3>u{},v{};for(int k=0;k<3;k++){u[k]=pos[b*3+k]-pos[a*3+k];v[k]=pos[c*3+k]-pos[a*3+k];}std::array<float,3>n{u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};for(auto id:{a,b,c})for(int k=0;k<3;k++)normal[id*3+k]+=n[k];}
 }
 for(size_t i=0;i<count;i++){float n=std::hypot(normal[i*3],normal[i*3+1],normal[i*3+2]);if(n>1e-8f)for(int a=0;a<3;a++)normal[i*3+a]/=n;else normal[i*3+1]=1;}
 if(d.rendering.contains("surfaceRanges"))for(auto &r:d.rendering["surfaceRanges"])for(size_t t=r.at("firstTriangle");t<=r.at("lastTriangle").get<size_t>()&&t<indices.size()/3;t++)for(int k=0;k<3;k++)for(int a=0;a<3;a++)colors[indices[t*3+k]*3+a]=1;
 Json attrs={{"POSITION",w.floats(pos,3,"VEC3",true)},{"NORMAL",w.floats(normal,3,"VEC3")},{"JOINTS_0",w.integers(owners,4,"VEC4",2)},{"WEIGHTS_0",w.floats(weights,4,"VEC4")},{"COLOR_0",w.floats(colors,3,"VEC3")}};
 j["materials"]=Json::array();
 // Split by triangle albedo: preserves authored lamp/letter ranges and imported colors.
 Json primitives=Json::array();std::map<std::array<float,3>,std::vector<unsigned>>groups;
 for(size_t t=0;t<indices.size()/3;t++){std::array<float,3>c{1,1,1};if(d.rendering.contains("surfaceRanges"))for(auto &r:d.rendering["surfaceRanges"]){if(t>=r.at("firstTriangle").get<size_t>()&&t<=r.at("lastTriangle").get<size_t>()){c=r.at("color").get<std::array<float,3>>();break;}}for(int a=0;a<3;a++)groups[c].push_back(indices[t*3+a]);}
 for(auto &[c,ix]:groups){int mat=j["materials"].size();j["materials"].push_back({{"pbrMetallicRoughness",{{"baseColorFactor",{c[0],c[1],c[2],1}},{"metallicFactor",0},{"roughnessFactor",.65}}},{"doubleSided",true}});primitives.push_back({{"attributes",attrs},{"indices",w.integers(ix,1,"SCALAR",4)},{"material",mat}});}
 j["meshes"]=Json::array({{{"name",d.name},{"primitives",primitives}}});Json jointIds=Json::array();for(size_t i=0;i<d.joints.size();i++)jointIds.push_back(i);
 j["skins"]=Json::array({{{"joints",jointIds},{"inverseBindMatrices",w.floats(ibm,16,"MAT4")}}});int meshNode=j["nodes"].size();roots.push_back(meshNode);j["nodes"].push_back({{"name","Skinned scene geometry"},{"mesh",0},{"skin",0}});
 int cameraStart=j["nodes"].size();j["cameras"]=Json::array();for(auto &c:d.cameras){auto p=camera_pose(c,1);float yfov=2*std::atan(36.f/(16.f/9)/(2*p[6]));int id=j["cameras"].size();j["cameras"].push_back({{"name",c.name},{"type","perspective"},{"perspective",{{"aspectRatio",16.f/9},{"yfov",yfov},{"znear",.01},{"zfar",1000}}}});roots.push_back(j["nodes"].size());j["nodes"].push_back({{"name",c.name},{"camera",id}});}
 if(d.cameras.empty())j.erase("cameras");
 Json skeletonRoots=Json::array();for(auto node:roots)if(node!=meshNode)skeletonRoots.push_back(node);int sceneRoot=j["nodes"].size();j["nodes"].push_back({{"name","Scene Root"},{"children",skeletonRoots}});roots=Json::array({sceneRoot,meshNode});j["skins"][0]["skeleton"]=sceneRoot;
 j["scenes"].push_back({{"name",d.name},{"nodes",roots},{"extras",{{"fps",d.fps},{"sourceFrameStart",1},{"sourceFrameEnd",d.end},{"durationSeconds",double(d.end)/d.fps},{"renderCamera",d.render_camera}}}});
 std::vector<float>times;for(int f=1;f<=d.end+1;f++)times.push_back(float(f-1)/d.fps);int time=w.floats(times,1,"SCALAR",true);
 Json samplers=Json::array(),channels=Json::array();std::vector<std::vector<TRS>>samples(cameraStart+d.cameras.size());
 for(int f=1;f<=d.end+1;f++){d.frame=std::min(f,d.end);d.evaluate_scene();for(size_t i=0;i<d.joints.size();i++){auto parent=d.joints[i].parent;auto local=parent<0?d.world[i]:multiply(inverse(d.world[parent]),d.world[i]);samples[i].push_back(decompose(local));}for(size_t i=0;i<d.cameras.size();i++){auto p=camera_pose(d.cameras[i],d.frame);samples[cameraStart+i].push_back(decompose(trs({p[0],p[1],p[2],p[3],p[4],p[5],1,1,1})));}}
 for(size_t i=0;i<samples.size();i++){if(samples[i].empty())continue;auto &s=samples[i];j["nodes"][i]["translation"]=s[0].t;j["nodes"][i]["rotation"]=s[0].q;j["nodes"][i]["scale"]=s[0].s;
 for(size_t f=1;f<s.size();f++){float dot=0;for(int a=0;a<4;a++)dot+=s[f-1].q[a]*s[f].q[a];if(dot<0)for(float &x:s[f].q)x=-x;}
 for(int path=0;path<3;path++){std::vector<float>v;for(auto &p:s){if(path==0)v.insert(v.end(),p.t.begin(),p.t.end());if(path==1)v.insert(v.end(),p.q.begin(),p.q.end());if(path==2)v.insert(v.end(),p.s.begin(),p.s.end());}int sampler=samplers.size();samplers.push_back({{"input",time},{"output",w.floats(v,path==1?4:3,path==1?"VEC4":"VEC3")},{"interpolation","LINEAR"}});channels.push_back({{"sampler",sampler},{"target",{{"node",i},{"path",path==0?"translation":path==1?"rotation":"scale"}}}});}}
 for(auto &primitive:primitives){for(auto &attribute:primitive["attributes"]){int view=j["accessors"][attribute.get<int>()]["bufferView"];j["bufferViews"][view]["target"]=34962;}int view=j["accessors"][primitive["indices"].get<int>()]["bufferView"];j["bufferViews"][view]["target"]=34963;}
 j["extras"]={{"bake","Final evaluated integer-frame TRS; last pose held one frame"},{"losses",{"Editable IK, constraints, layers and curves become baked TRS","Camera focal length is sampled at source frame 1","Textures, lights, procedural ground, render settings and editor overlays are not exported","Subframe interpolation is linear; sheared local transforms are rejected"}}};
 j["animations"]=Json::array({{{"name",d.name},{"samplers",samplers},{"channels",channels}}});while(w.bin.size()%4)w.bin.push_back(0);j["buffers"]=Json::array({{{"byteLength",w.bin.size()}}});auto json=j.dump();while(json.size()%4)json+=' ';std::vector<unsigned char>out;Writer::word(out,0x46546c67);Writer::word(out,2);Writer::word(out,12+8+json.size()+8+w.bin.size());Writer::word(out,json.size());Writer::word(out,0x4e4f534a);out.insert(out.end(),json.begin(),json.end());Writer::word(out,w.bin.size());Writer::word(out,0x004e4942);out.insert(out.end(),w.bin.begin(),w.bin.end());return out;
}
}

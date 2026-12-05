#include "rendering.hpp"
#include <algorithm>
#include <numeric>
namespace studio {
static Vector3 sub(Vector3 a,Vector3 b){for(int k=0;k<3;k++)a[k]-=b[k];return a;}
static float dot(Vector3 a,Vector3 b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static Vector3 cross(Vector3 a,Vector3 b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
static Vector3 unit(Vector3 a){float n=std::sqrt(dot(a,a));if(n<1e-7f)return {0,1,0};for(float &v:a)v/=n;return a;}
Json default_rendering(){return {{"mode","Solid"},{"ambient",.22f},{"shadows",true},{"ground",true},{"texture","checker"}};}
Json default_lights(){return Json::array({{{"type","directional"},{"enabled",true},{"color",{1,.94,.84}},{"intensity",.85f},{"vector",{-1,-2,-1}}}});}
void validate_rendering(const Json &s,const Json &lights){
  auto engine=s.value("engine",std::string("Preview"));if(engine!="Preview"&&engine!="RayTracing")throw std::runtime_error("Invalid render engine");
  auto backend=s.value("rayBackend",std::string("CPU"));if(backend!="CPU"&&backend!="GPU")throw std::runtime_error("Invalid ray backend");
  int height=s.value("outputHeight",720);if(height!=720&&height!=1080)throw std::runtime_error("Invalid output resolution");
  std::string mode=s.at("mode"),tex=s.at("texture");
  if(mode!="Solid"&&mode!="Textured"&&mode!="Wireframe")throw std::runtime_error("Invalid display mode");
  float ambient=s.at("ambient");if(!std::isfinite(ambient)||ambient<0||ambient>1)throw std::runtime_error("Invalid ambient light");
  s.at("shadows").get<bool>();s.at("ground").get<bool>();
  for(auto name:{"backgroundColor","groundColor"})if(s.contains(name)){auto c=s.at(name).get<Vector3>();for(float v:c)if(!std::isfinite(v)||v<0||v>1)throw std::runtime_error("Invalid studio color");}
  if(s.contains("surfaceRanges")){const auto &ranges=s.at("surfaceRanges");if(!ranges.is_array()||ranges.size()>128)throw std::runtime_error("Invalid surface ranges");for(const auto &r:ranges){int a=r.at("firstTriangle"),b=r.at("lastTriangle");if(a<0||b<a)throw std::runtime_error("Invalid surface range");for(float v:r.at("color").get<Vector3>())if(!std::isfinite(v)||v<0||v>1)throw std::runtime_error("Invalid surface color");}}
  if(s.contains("groundReflection")){float v=s.at("groundReflection");if(!std::isfinite(v)||v<0||v>1)throw std::runtime_error("Invalid ground reflection");}
  if(tex!="checker"&&tex!="fabric"&&tex!="custom")throw std::runtime_error("Unknown texture asset");
  if(tex=="custom"){
    int w=s.at("width"),h=s.at("height");std::string pixels=s.at("pixels");
    if(w<1||h<1||w>512||h>512||pixels.size()!=size_t(w)*h*8||pixels.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)throw std::runtime_error("Invalid embedded texture (maximum 512 x 512 RGBA)");
  }
  if(!lights.is_array()||lights.size()>8)throw std::runtime_error("Maximum eight scene lights");
  for(auto &l:lights){std::string type=l.at("type");if(type!="directional"&&type!="point")throw std::runtime_error("Invalid light type");l.at("enabled").get<bool>();
    float intensity=l.at("intensity");if(!std::isfinite(intensity)||intensity<0||intensity>10)throw std::runtime_error("Invalid light intensity");
    auto color=l.at("color").get<Vector3>(),v=l.at("vector").get<Vector3>();for(int a=0;a<3;a++){if(!std::isfinite(color[a])||color[a]<0||color[a]>1||!std::isfinite(v[a])||std::abs(v[a])>100)throw std::runtime_error("Invalid light color or vector");}
    if(type=="directional"&&dot(v,v)<1e-8f)throw std::runtime_error("Direction cannot be zero");
  }
}
TexturePixels texture_pixels(const Json &s){
  TexturePixels t;std::string asset=s.at("texture");
  if(asset=="custom"){
    t.width=s.at("width");t.height=s.at("height");std::string hex=s.at("pixels");t.rgba.resize(t.width*t.height*4);
    auto nib=[](char c){return c<='9'?c-'0':(c|32)-'a'+10;};for(size_t i=0;i<t.rgba.size();i++)t.rgba[i]=nib(hex[i*2])*16+nib(hex[i*2+1]);
  }else{t.rgba.resize(64*64*4);for(int y=0;y<64;y++)for(int x=0;x<64;x++){auto i=(y*64+x)*4;if(asset=="checker"){bool a=((x/8)^(y/8))&1;t.rgba[i]=a?225:45;t.rgba[i+1]=a?178:110;t.rgba[i+2]=a?88:155;}else{int weave=(x%4==0?25:0)+(y%4==0?25:0)+((x+y)%2)*12;t.rgba[i]=120+weave;t.rgba[i+1]=73+weave;t.rgba[i+2]=52+weave;}t.rgba[i+3]=255;}}
  return t;
}
ShadowScene::ShadowScene(const std::vector<float> &p,const std::vector<unsigned> &indices){
  for(size_t i=0;i+2<indices.size();i+=3){Face f;Vector3* vs[]={&f.a,&f.b,&f.c};for(int j=0;j<3;j++)for(int k=0;k<3;k++)(*vs[j])[k]=p.at(indices[i+j]*3+k);
    for(int k=0;k<3;k++){f.lo[k]=std::min({f.a[k],f.b[k],f.c[k]});f.hi[k]=std::max({f.a[k],f.b[k],f.c[k]});f.center[k]=(f.a[k]+f.b[k]+f.c[k])/3;}faces.push_back(f);}
  if(!faces.empty())build(0,int(faces.size()));
}
int ShadowScene::build(int first,int count){
  Node n;n.first=first;n.count=count;n.lo=faces[first].lo;n.hi=faces[first].hi;
  for(int i=first;i<first+count;i++)for(int k=0;k<3;k++){n.lo[k]=std::min(n.lo[k],faces[i].lo[k]);n.hi[k]=std::max(n.hi[k],faces[i].hi[k]);}
  int id=int(nodes.size());nodes.push_back(n);if(count<=8)return id;
  int axis=0;for(int k=1;k<3;k++)if(n.hi[k]-n.lo[k]>n.hi[axis]-n.lo[axis])axis=k;
  int mid=first+count/2;std::nth_element(faces.begin()+first,faces.begin()+mid,faces.begin()+first+count,[&](auto &a,auto &b){return a.center[axis]<b.center[axis];});
  int left=build(first,count/2),right=build(mid,count-count/2);nodes[id].left=left;nodes[id].right=right;return id;
}
bool ShadowScene::occluded(Vector3 o,Vector3 d,float distance) const {
  if(nodes.empty())return false;std::vector<int> stack{0};
  while(!stack.empty()){auto &n=nodes[stack.back()];stack.pop_back();float lo=.0005f,hi=distance;bool hit=true;
    for(int k=0;k<3;k++){if(std::abs(d[k])<1e-8f){if(o[k]<n.lo[k]||o[k]>n.hi[k])hit=false;}else{float a=(n.lo[k]-o[k])/d[k],b=(n.hi[k]-o[k])/d[k];lo=std::max(lo,std::min(a,b));hi=std::min(hi,std::max(a,b));}}if(!hit||hi<lo)continue;
    if(n.left>=0){stack.push_back(n.left);stack.push_back(n.right);continue;}
    for(int i=n.first;i<n.first+n.count;i++){auto &f=faces[i];auto e1=sub(f.b,f.a),e2=sub(f.c,f.a),h=cross(d,e2);float det=dot(e1,h);if(std::abs(det)<1e-9f)continue;float inv=1/det;auto s=sub(o,f.a);float u=inv*dot(s,h);if(u<0||u>1)continue;auto q=cross(s,e1);float v=inv*dot(d,q),t=inv*dot(e2,q);if(v>=0&&u+v<=1&&t>.0005f&&t<distance)return true;}
  }return false;
}
Lighting::Lighting(const Json &s,const Json &ls):ambient(s.at("ambient")),shadows(s.at("shadows")){
  for(auto &l:ls)lights.push_back({l.at("enabled"),l.at("type")=="point",l.at("color").get<Vector3>(),l.at("vector").get<Vector3>(),l.at("intensity")});
}
unsigned Lighting::bits(Vector3 p,Vector3 normal,const ShadowScene &scene) const {
  unsigned bits=0;normal=unit(normal);for(int i=0;i<int(lights.size());i++){
    auto &l=lights[i];if(!l.enabled)continue;Vector3 ray=l.point?sub(l.vector,p):Vector3{-l.vector[0],-l.vector[1],-l.vector[2]};float distance=l.point?std::sqrt(dot(ray,ray)):1000;ray=unit(ray);auto origin=p;for(int k=0;k<3;k++)origin[k]+=normal[k]*.001f;
    if(scene.occluded(origin,ray,distance-.002f))bits|=1u<<i;
  }return bits;
}
Vector3 Lighting::surface(const std::vector<float> &positions,const std::vector<float> &normals,std::array<unsigned,3> ids,const ShadowScene &scene) const {Vector3 p{},n{};for(auto id:ids)for(int k=0;k<3;k++){p[k]+=positions[id*3+k]/3;n[k]+=normals[id*3+k]/3;}return color(p,n,&scene);}
Vector3 Lighting::color(Vector3 p,Vector3 normal,const ShadowScene* scene) const {
  Vector3 out{ambient,ambient,ambient};normal=unit(normal);
  for(auto &l:lights){if(!l.enabled)continue;Vector3 ray=l.point?sub(l.vector,p):Vector3{-l.vector[0],-l.vector[1],-l.vector[2]};float distance=l.point?std::sqrt(dot(ray,ray)):1000;ray=unit(ray);
    float diffuse=std::max(0.f,dot(normal,ray));if(diffuse==0)continue;Vector3 origin=p;for(int k=0;k<3;k++)origin[k]+=normal[k]*.001f;
    if(scene&&shadows&&scene->occluded(origin,ray,distance-.002f))continue;
    float amount=l.intensity*diffuse/(l.point?1+.12f*distance*distance:1);for(int k=0;k<3;k++)out[k]+=l.color[k]*amount;
  }for(float &v:out)v=std::clamp(v,0.f,1.f);return out;
}
unsigned shadow_bits(const Json &ls,Vector3 p,Vector3 n,const ShadowScene &scene){return Lighting(default_rendering(),ls).bits(p,n,scene);}
Vector3 surface_light(const Document &d,const std::vector<float> &p,const std::vector<float> &n,std::array<unsigned,3> ids,const ShadowScene &scene){return Lighting(d.rendering,d.lights).surface(p,n,ids,scene);}
Vector3 light_color(const Json &s,const Json &ls,Vector3 p,Vector3 n,const ShadowScene *scene){return Lighting(s,ls).color(p,n,scene);}
}

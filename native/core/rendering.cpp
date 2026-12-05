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
  std::string mode=s.at("mode"),tex=s.at("texture");
  if(mode!="Solid"&&mode!="Textured"&&mode!="Wireframe")throw std::runtime_error("Invalid display mode");
  float ambient=s.at("ambient");if(!std::isfinite(ambient)||ambient<0||ambient>1)throw std::runtime_error("Invalid ambient light");
  s.at("shadows").get<bool>();s.at("ground").get<bool>();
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
Lighting::Lighting(const Json &s,const Json &ls):ambient(s.at("ambient")),shadows(s.at("shadows")){
  for(auto &l:ls)lights.push_back({l.at("enabled"),l.at("type")=="point",l.at("color").get<Vector3>(),l.at("vector").get<Vector3>(),l.at("intensity")});
}
Vector3 Lighting::surface(const std::vector<float> &positions,const std::vector<float> &normals,std::array<unsigned,3> ids) const {Vector3 p{},n{};for(auto id:ids)for(int k=0;k<3;k++){p[k]+=positions[id*3+k]/3;n[k]+=normals[id*3+k]/3;}return color(p,n);}
Vector3 Lighting::color(Vector3 p,Vector3 normal) const {
  Vector3 out{ambient,ambient,ambient};normal=unit(normal);
  for(auto &l:lights){if(!l.enabled)continue;Vector3 ray=l.point?sub(l.vector,p):Vector3{-l.vector[0],-l.vector[1],-l.vector[2]};float distance=l.point?std::sqrt(dot(ray,ray)):1000;ray=unit(ray);
    float diffuse=std::max(0.f,dot(normal,ray));if(diffuse==0)continue;Vector3 origin=p;for(int k=0;k<3;k++)origin[k]+=normal[k]*.001f;
    float amount=l.intensity*diffuse/(l.point?1+.12f*distance*distance:1);for(int k=0;k<3;k++)out[k]+=l.color[k]*amount;
  }for(float &v:out)v=std::clamp(v,0.f,1.f);return out;
}
Vector3 surface_light(const Document &d,const std::vector<float> &p,const std::vector<float> &n,std::array<unsigned,3> ids){return Lighting(d.rendering,d.lights).surface(p,n,ids);}
Vector3 light_color(const Json &s,const Json &ls,Vector3 p,Vector3 n){return Lighting(s,ls).color(p,n);}
}

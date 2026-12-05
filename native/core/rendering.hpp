#pragma once
#include "rig.hpp"
#include <span>
namespace studio {
Json default_rendering();
Json default_lights();
void validate_rendering(const Json&,const Json&);
struct TexturePixels {int width=64,height=64;std::vector<unsigned char> rgba;};
TexturePixels texture_pixels(const Json&);
// BVH is rebuilt from the evaluated CPU vertex arena, including skinning and edits.
class ShadowScene {
  struct Face {Vector3 a,b,c,lo,hi,center;};
  struct Node {Vector3 lo,hi;int first,count,left=-1,right=-1;};
  std::vector<Face> faces;
  std::vector<Node> nodes;
  int build(int,int);
public:
  ShadowScene(const std::vector<float>&,const std::vector<unsigned>&);
  bool occluded(Vector3 origin,Vector3 direction,float distance) const;
};
class Lighting {
  struct Light {bool enabled,point;Vector3 color,vector;float intensity;};
  std::vector<Light> lights;
  float ambient;
  bool shadows;
public:
  Lighting(const Json&,const Json&);
  Vector3 color(Vector3,Vector3,const ShadowScene*) const;
  unsigned bits(Vector3,Vector3,const ShadowScene&) const;
  Vector3 surface(const std::vector<float>&,const std::vector<float>&,std::array<unsigned,3>,const ShadowScene&) const;
};
Vector3 surface_light(const Document&,const std::vector<float>&,const std::vector<float>&,std::array<unsigned,3>,const ShadowScene&);
unsigned shadow_bits(const Json &lights,Vector3 p,Vector3 normal,const ShadowScene&);
Vector3 light_color(const Json &settings,const Json &lights,Vector3 p,Vector3 normal,const ShadowScene* scene=nullptr);
}

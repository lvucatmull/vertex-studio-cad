#pragma once
#include "rig.hpp"
#include <span>
namespace studio {
Json default_rendering();
Json default_lights();
void validate_rendering(const Json&,const Json&);
struct TexturePixels {int width=64,height=64;std::vector<unsigned char> rgba;};
TexturePixels texture_pixels(const Json&);
class Lighting {
  struct Light {bool enabled,point;Vector3 color,vector;float intensity;};
  std::vector<Light> lights;
  float ambient;
  bool shadows;
public:
  Lighting(const Json&,const Json&);
  Vector3 color(Vector3,Vector3) const;
  Vector3 surface(const std::vector<float>&,const std::vector<float>&,std::array<unsigned,3>) const;
};
Vector3 surface_light(const Document&,const std::vector<float>&,const std::vector<float>&,std::array<unsigned,3>);
Vector3 light_color(const Json &settings,const Json &lights,Vector3 p,Vector3 normal);
}

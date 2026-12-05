#pragma once
#include "rig.hpp"
#include <span>
namespace studio {
Json default_rendering();
Json default_lights();
void validate_rendering(const Json&,const Json&);
struct TexturePixels {int width=64,height=64;std::vector<unsigned char> rgba;};
TexturePixels texture_pixels(const Json&);
}

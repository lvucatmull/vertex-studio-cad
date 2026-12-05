#pragma once
#include "animation.hpp"
#include "../vendor/json.hpp"
namespace studio {
// Transform convention matches joints: T * Rz * Ry * Rx; camera looks down local -Z.
struct ShotCamera {
  std::string name;
  std::array<Channel,7> channels; // XYZ, Euler XYZ degrees, focal length mm
};
using CameraPose = std::array<float,7>;
CameraPose camera_pose(const ShotCamera&,float frame);
nlohmann::json save_cameras(const std::vector<ShotCamera>&);
std::vector<ShotCamera> load_cameras(const nlohmann::json&,int end);
void validate_camera_pose(const CameraPose&);
}

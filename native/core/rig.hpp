#pragma once
#include "document.hpp"
namespace studio {
using Vector3 = std::array<float, 3>;
struct RigPoint {
  Vector3 position;
  std::array<Vector3, 3> axes;
  int parent;
};
std::vector<RigPoint> evaluated_rig(const Document &document);
// Applies deltas in the evaluated joint's local frame, independent of camera/platform.
void local_delta(Document &document, int joint, int axis, const std::string &tool, float amount,
                 bool legacy = false);
void transform_delta(Document &, int joint, int axis, const std::string &tool, float amount, bool world, float snap = 0);
} // namespace studio

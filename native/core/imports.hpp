#pragma once
#include "document.hpp"
namespace studio {
// Embedded, platform-independent triangle meshes. No external paths are read.
int validate_imports(const Json &models,const std::vector<Joint> &base);
Joint imported_joint(const Json &model);
std::vector<Joint> imported_joints(const Json &model,int offset);
}

#pragma once
#include "rig.hpp"
#include <algorithm>
#include <string>
namespace studio::viewmath {
#include "view_math.hpp"
}
namespace studio {
struct ViewCamera {
  Matrix matrix;
  float x,y,width,height;
  ViewCamera(std::array<float,3> orbit,Vector3 center,float x,float y,float width,float height);
  ViewCamera(CameraPose,float x,float y,float width,float height);
  Vector3 project(Vector3 p) const;
};
struct DrawTriangle { unsigned a,b,c; float depth,shade; };
struct SceneDrawing { std::vector<Vector3> vertices; std::vector<DrawTriangle> triangles; };
SceneDrawing scene_drawing(const ViewCamera &,const std::vector<float> &positions,const std::vector<float> &normals,const std::vector<unsigned> &indices);
struct RigDrawing {
  std::vector<Vector3> points;
  std::vector<std::array<Vector3,3>> axes;
  std::array<std::vector<Vector3>,3> rings;
  std::array<std::array<Vector3,3>,3> planes;
};
RigDrawing rig_drawing(const Document &,const ViewCamera &,int selected,float handle_scale,bool world=false);
float rotation_pointer_angle(const std::array<Vector3,3> &plane,float x,float y);
Vector3 local_axis_tip(const Document &,int joint,int axis);
}

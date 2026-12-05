#pragma once
#include "graphics.hpp"
#include <span>
namespace studio {
struct Ray {Vector3 origin,direction;};
struct RayHit {float distance=1e30f;Vector3 position{},normal{};int triangle=-1;float u=0,v=0;};
// Immutable evaluated mesh snapshot. Rebuild after skinning, edits or frame changes.
class RayScene {
  struct Face {Vector3 a,e1,e2,n[3],lo,hi,center;int id;};
  struct Node {Vector3 lo,hi;int first,count,left=-1,right=-1;};
  std::vector<Face> faces_;std::vector<Node> nodes_;
  int build(int,int);
public:
  RayScene(std::span<const float>,std::span<const float>,std::span<const unsigned>);
  bool intersect(const Ray&,RayHit&,bool any=false) const;
};
struct RayOptions {int width=1920,height=1080,samples=4,shadow_samples=4;bool reflections=true;};
struct RayImage {int width,height;std::vector<unsigned char> rgba;double milliseconds;};
// Platform independent CPU path: no UI, GPU, file or encoder dependencies.
RayImage raytrace(const ViewCamera&,std::span<const float> positions,std::span<const float> normals,
                  std::span<const unsigned> indices,const Json &settings,const Json &lights,float floor,const RayOptions&,
                  std::span<const std::array<float,2>> uv={});
}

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
  void pack(std::vector<float>& faces,std::vector<float>& nodes,std::span<const unsigned>,std::span<const std::array<float,2>>,const Json& settings) const;
};
struct RayOptions {int width=1920,height=1080,samples=4,shadow_samples=4;bool reflections=true;};
struct RayImage {int width,height;std::vector<unsigned char> rgba;double milliseconds;};
// Appearance is resolved once in Core for CPU and both GPU adapters.
struct RayAppearance {
 Vector3 background,ground;float reflection;Json ranges;
 explicit RayAppearance(const Json&);
 bool albedo(int triangle,Vector3&) const;
};
// Storage ABI: faces are 8 vec4 (a/e1/e2/n0/n1/n2/UV01/UV2+flag);
// a.w marks a surface override; e1.w/e2.w/n0.w carry its RGB.
// nodes are 3 vec4 (lo+first/hi+count/children). Parameters: inverse matrix,
// dimensions/samples, floor/lighting flags, material, counts, then 16 sample pairs; vec4 16 background+reflection, 17 ground+reserved.
struct RayPacket {std::vector<float> faces,nodes,parameters,lights;std::vector<unsigned> texture;};
RayPacket ray_packet(const ViewCamera&,std::span<const float>,std::span<const float>,std::span<const unsigned>,const Json&,const Json&,float,const RayOptions&,std::span<const std::array<float,2>>);
std::array<float,2> ray_sample(int samples,int index);
// Platform independent CPU path: no UI, GPU, file or encoder dependencies.
RayImage raytrace(const ViewCamera&,std::span<const float> positions,std::span<const float> normals,
                  std::span<const unsigned> indices,const Json &settings,const Json &lights,float floor,const RayOptions&,
                  std::span<const std::array<float,2>> uv={});
}

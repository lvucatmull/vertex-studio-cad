#include "graphics.hpp"
#include <limits>
namespace studio {
ViewCamera::ViewCamera(std::array<float,3> orbit,Vector3 center,float x,float y,float width,float height):x(x),y(y),width(width),height(height){
  using namespace viewmath;
  Vec3 c{center[0],center[1],center[2]},eye{c.x+std::sin(orbit[0])*std::cos(orbit[1])*orbit[2],c.y+std::sin(orbit[1])*orbit[2],c.z+std::cos(orbit[0])*std::cos(orbit[1])*orbit[2]};
  matrix=viewmath::multiply(perspective(.75049f,width/std::max(height,1.f),.01f,100.f),look_at(eye,c,{0,1,0})).value;
}
ViewCamera::ViewCamera(CameraPose p,float x,float y,float width,float height):x(x),y(y),width(width),height(height){
  validate_camera_pose(p);
  std::array<float,9> t{p[0],p[1],p[2],p[3],p[4],p[5],1,1,1};
  float vertical=2*std::atan(36.f/(width/std::max(height,1.f))/(2*p[6]));
  matrix=multiply(viewmath::perspective(vertical,width/std::max(height,1.f),.01f,1000.f).value,inverse(trs(t)));
}
Vector3 ViewCamera::project(Vector3 p) const {
  float w=matrix[3]*p[0]+matrix[7]*p[1]+matrix[11]*p[2]+matrix[15];
  if(std::abs(w)<1e-8f)w=std::copysign(1e-8f,w);
  auto q=point(matrix,p);return {x+(q[0]/w+1)*width*.5f,y+(1-q[1]/w)*height*.5f,w};
}
SceneDrawing scene_drawing(const ViewCamera &camera,const std::vector<float> &positions,const std::vector<float> &normals,const std::vector<unsigned> &indices){
  SceneDrawing out;
  for(size_t i=0;i+2<positions.size();i+=3)out.vertices.push_back(camera.project({positions[i],positions[i+1],positions[i+2]}));
  for(size_t i=0;i+2<indices.size();i+=3){unsigned a=indices[i],b=indices[i+1],c=indices[i+2];if(a>=out.vertices.size()||b>=out.vertices.size()||c>=out.vertices.size()||a*3+2>=normals.size())throw std::runtime_error("Invalid drawing mesh");out.triangles.push_back({a,b,c,out.vertices[a][2]+out.vertices[b][2]+out.vertices[c][2],.45f+.5f*std::abs(normals[a*3+1]*.7f+normals[a*3+2]*.3f)});}
  std::stable_sort(out.triangles.begin(),out.triangles.end(),[](auto a,auto b){return a.depth>b.depth;});return out;
}
RigDrawing rig_drawing(const Document &d,const ViewCamera &camera,int selected,float scale,bool world){
  RigDrawing out;auto rig=evaluated_rig(d);
  if(world)for(auto &p:rig)for(int a=0;a<3;a++){p.axes[a]={0,0,0};p.axes[a][a]=1;}
  for(auto &p:rig){out.points.push_back(camera.project(p.position));std::array<Vector3,3> axes;for(int a=0;a<3;a++){auto tip=p.position;for(int c=0;c<3;c++)tip[c]+=p.axes[a][c]*d.camera[2]*.12f*scale;axes[a]=camera.project(tip);}out.axes.push_back(axes);}
  if(selected<0||selected>=int(rig.size()))return out;
  auto &p=rig[selected];float radius=camera.project(p.position)[2]*(2*std::tan(.75049f*.5f))*48*scale/std::max(camera.height,1.f);
  for(int a=0;a<3;a++){
    auto n=p.axes[a],u=p.axes[(a+1)%3];float dot=0;for(int c=0;c<3;c++)dot+=n[c]*u[c];for(int c=0;c<3;c++)u[c]-=n[c]*dot;
    float length=std::max(std::hypot(u[0],u[1],u[2]),1e-8f);for(float &x:u)x/=length;
    Vector3 v{n[1]*u[2]-n[2]*u[1],n[2]*u[0]-n[0]*u[2],n[0]*u[1]-n[1]*u[0]};
    out.planes[a][0]=camera.project(p.position);for(int i=0;i<2;i++){auto q=p.position;for(int c=0;c<3;c++)q[c]+=(i==0?u[c]:v[c])*radius;out.planes[a][i+1]=camera.project(q);}
    for(int i=0;i<=128;i++){float t=i*2*viewmath::kPi/128;auto q=p.position;for(int c=0;c<3;c++)q[c]+=radius*(std::cos(t)*u[c]+std::sin(t)*v[c]);out.rings[a].push_back(camera.project(q));}
  }
  return out;
}
float rotation_pointer_angle(const std::array<Vector3,3> &p,float mx,float my){
  float x=mx-p[0][0],y=my-p[0][1];float a=(p[1][0]-p[0][0])*p[1][2]-x*(p[1][2]-p[0][2]);float b=(p[2][0]-p[0][0])*p[2][2]-x*(p[2][2]-p[0][2]);float c=(p[1][1]-p[0][1])*p[1][2]-y*(p[1][2]-p[0][2]);float e=(p[2][1]-p[0][1])*p[2][2]-y*(p[2][2]-p[0][2]);float det=a*e-b*c;if(std::abs(det)<.001f)return std::numeric_limits<float>::quiet_NaN();return std::atan2((a*y-x*c)*p[0][2]/det,(x*e-b*y)*p[0][2]/det);
}
Vector3 local_axis_tip(const Document &d,int j,int axis){auto p=point(d.world.at(j),{0,0,0});for(int c=0;c<3;c++)p[c]+=d.world[j][axis*4+c]/d.posed(j,6+axis);return p;}
}

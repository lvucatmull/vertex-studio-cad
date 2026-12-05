#include "rig.hpp"
#include <algorithm>
namespace studio {
std::vector<RigPoint> evaluated_rig(const Document &d) {
  std::vector<RigPoint> result;
  for (size_t j = 0; j < d.joints.size(); j++) {
    RigPoint p;
    p.parent = d.joints[j].parent;
    p.position = point(d.world[j], {0, 0, 0});
    for (int a = 0; a < 3; a++) {
      Vector3 v{};
      v[a] = 1;
      v = point(d.world[j], v, true);
      float length = std::hypot(v[0], v[1], v[2]);
      for (float &c : v)
        c /= std::max(length, 1e-8f);
      p.axes[a] = v;
    }
    result.push_back(p);
  }
  return result;
}
void transform_delta(Document &d,int j,int axis,const std::string &tool,float amount,bool world,float snap) {
  if(!std::isfinite(snap)||snap<0||snap>1000 || !std::isfinite(amount))
    throw std::runtime_error("Invalid snap or delta");
  if(snap>0) amount=std::round(amount/snap)*snap;
  if(!world || tool=="Scale"){local_delta(d,j,axis,tool,amount);return;}
  if(j<0||j>=int(d.joints.size())||axis<0||axis>2||std::abs(amount)>1000)
    throw std::runtime_error("Invalid world delta");
  auto parent=d.joints[j].parent;
  Matrix p=multiply(parent<0?identity():d.world[parent],d.joints[j].bind);
  Vector3 axisVector{};axisVector[axis]=1;
  auto local=point(inverse(p),axisVector,true);
  std::array<float,9> values;
  for(int c=0;c<9;c++)values[c]=d.posed(j,c);
  if(tool=="Move"){
    for(int c=0;c<3;c++)values[c]+=local[c]*amount;
  }else if(tool=="Rotate"){
    // A rotated nonuniform parent can introduce shear, which local TRS cannot represent.
    float len[3]{};
    for(int a=0;a<3;a++)len[a]=std::hypot(p[a*4],p[a*4+1],p[a*4+2]);
    for(int a=0;a<3;a++)for(int b=a+1;b<3;b++){
      float dot=0;for(int c=0;c<3;c++)dot+=p[a*4+c]*p[b*4+c];
      if(std::abs(len[a]-len[b])>1e-4f*std::max(len[a],len[b]) ||
         std::abs(dot)>1e-4f*len[a]*len[b])
        throw std::runtime_error("World rotation requires a uniform, unsheared parent; use Local");
    }
    float length=std::hypot(local[0],local[1],local[2]);
    for(float &v:local)v/=length;
    float x=local[0],y=local[1],z=local[2],a=amount*.01745329252f,c=std::cos(a),s=std::sin(a),t=1-c;
    Matrix r={t*x*x+c,t*x*y+s*z,t*x*z-s*y,0,t*x*y-s*z,t*y*y+c,t*y*z+s*x,0,t*x*z+s*y,t*y*z-s*x,t*z*z+c,0,0,0,0,1};
    auto v=values;v[0]=v[1]=v[2]=0;v[6]=v[7]=v[8]=1;
    r=multiply(r,trs(v));
    float ry=std::asin(std::clamp(-r[2],-1.f,1.f));
    values[3]=(std::abs(std::cos(ry))>1e-5f?std::atan2(r[6],r[10]):std::atan2(-r[9],r[5]))*57.295779513f;
    values[4]=ry*57.295779513f;
    values[5]=(std::abs(std::cos(ry))>1e-5f?std::atan2(r[1],r[0]):0)*57.295779513f;
  }else throw std::runtime_error("Unknown transform tool");
  for(int c=0;c<9;c++){values[c]=d.restricted(j,c,values[c]);Document::validate_value(values[c],c);}
  for(int c=0;c<9;c++)if(std::abs(values[c]-d.posed(j,c))>1e-6f)d.draft[{j,c}]=values[c];
  d.evaluate_scene();
}
void local_delta(Document &d, int j, int axis, const std::string &tool, float amount, bool legacy) {
  if (j < 0 || j >= int(d.joints.size()) || axis < 0 || axis > 2 || !std::isfinite(amount) ||
      std::abs(amount) > 1000)
    throw std::runtime_error("Invalid local delta");
  std::array<float, 9> v;
  for (int c = 0; c < 9; c++)
    v[c] = d.posed(j, c);
  if (tool == "Move") {
    // Translation channels are before local rotation: rotate the local delta into that space.
    auto rotation = v;
    rotation[0] = rotation[1] = rotation[2] = 0;
    rotation[6] = rotation[7] = rotation[8] = 1;
    Vector3 delta{};
    delta[axis] = amount;
    delta = point(trs(rotation), delta, true);
    for (int a = 0; a < 3; a++)
      v[a] += delta[a];
  } else if (tool == "Rotate") {
    std::array<float, 9> rotation{0, 0, 0, v[3], v[4], v[5], 1, 1, 1},
        delta{0, 0, 0, 0, 0, 0, 1, 1, 1};
    delta[3 + axis] = amount;
    auto r = multiply(trs(rotation), trs(delta));
    float y = std::asin(std::clamp(-r[2], -1.f, 1.f)), x, z;
    if (std::abs(std::cos(y)) > 1e-5f) {
      x = std::atan2(r[6], r[10]);
      z = std::atan2(r[1], r[0]);
    } else {
      x = std::atan2(-r[9], r[5]);
      z = 0;
    }
    v[3] = x * 57.295779513f;
    v[4] = y * 57.295779513f;
    v[5] = z * 57.295779513f;
  } else if (tool == "Scale")
    v[6 + axis] = std::clamp(v[6 + axis] + amount, .01f, 100.f);
  else
    throw std::runtime_error("Unknown transform tool");
  // One completed drag is one legacy undo transaction; explicit mode leaves a draft.
  for(int c=0;c<9;c++)v[c]=d.restricted(j,c,v[c]);
  if (legacy)
    d.checkpoint();
  for (int c = 0; c < 9; c++)
    if (std::abs(v[c] - d.posed(j, c)) > 1e-6f) {
      Document::validate_value(v[c], c);
      if (legacy) {
        auto &ch = d.joints[j].channels[c];
        ch.value = v[c];
        if (!ch.keys.empty())
          d.upsert(ch, int(std::round(d.frame)), v[c], "linear", false);
      } else
        d.draft[{j, c}] = v[c];
    }
  d.evaluate_scene();
}
} // namespace studio

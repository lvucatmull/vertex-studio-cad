#include "document.hpp"
#include <algorithm>
#include <functional>
namespace studio {
using V = std::array<float,3>;
static V sub(V a,V b){for(int i=0;i<3;i++)a[i]-=b[i];return a;}
static V add(V a,V b){for(int i=0;i<3;i++)a[i]+=b[i];return a;}
static V mul(V a,float b){for(float &x:a)x*=b;return a;}
static float dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
static float length(V a){return std::sqrt(dot(a,a));}
static V unit(V a){float l=length(a);return l>1e-7f?mul(a,1/l):V{1,0,0};}
static V pos(const Matrix &m){return {m[12],m[13],m[14]};}
static Matrix rotation(Matrix m){for(int c=0;c<3;c++){float l=length({m[c*4],m[c*4+1],m[c*4+2]});for(int r=0;r<3;r++)m[c*4+r]/=std::max(l,1e-8f);}m[12]=m[13]=m[14]=0;return m;}
static Matrix between(V a,V b){
  a=unit(a);b=unit(b);float d=std::clamp(dot(a,b),-1.f,1.f);V v=cross(a,b);
  if(d<-.99999f){v=unit(cross(a,std::abs(a[0])<.8f?V{1,0,0}:V{0,1,0}));Matrix m=identity();for(int c=0;c<3;c++)for(int r=0;r<3;r++)m[c*4+r]=2*v[c]*v[r]-(c==r?1:0);return m;}
  Matrix k{};k[1]=v[2];k[2]=-v[1];k[4]=-v[2];k[6]=v[0];k[8]=v[1];k[9]=-v[0];
  Matrix kk=multiply(k,k),m=identity();for(int i=0;i<16;i++)m[i]+=k[i]+kk[i]/std::max(1+d,1e-8f);return m;
}
// Transform an entire evaluated subtree; channels and bind transforms stay untouched.
static void transform_tree(Document &d,int root,const Matrix &delta){
  for(int i=root;i<int(d.joints.size());i++){int j=i;while(j>=0 && j!=root)j=d.joints[j].parent;if(j==root)d.world[i]=multiply(delta,d.world[i]);}
}
static void set_world(Document &d,int j,Matrix m){
  {
    auto &joint=d.joints[j];auto parent=joint.parent<0?identity():d.world[joint.parent];
    auto local=multiply(inverse(joint.bind),multiply(inverse(parent),m));
    std::array<float,9> v{local[12],local[13],local[14],0,0,0,1,1,1};
    for(int a=0;a<3;a++){v[6+a]=length({local[a*4],local[a*4+1],local[a*4+2]});for(int b=0;b<3;b++)local[a*4+b]/=std::max(v[6+a],1e-8f);}
    float y=std::asin(std::clamp(-local[2],-1.f,1.f));
    v[3]=(std::abs(std::cos(y))>1e-5f?std::atan2(local[6],local[10]):std::atan2(-local[9],local[5]))*57.295779513f;
    v[4]=y*57.295779513f;v[5]=(std::abs(std::cos(y))>1e-5f?std::atan2(local[1],local[0]):0)*57.295779513f;
    for(int c=0;c<6;c++)v[c]=d.restricted(j,c,v[c]);
    for(int c=0;c<9;c++)d.solved[{j,c}]=v[c];
    if(d.has_local_rules(j))m=multiply(parent,multiply(joint.bind,trs(v)));
  }
  transform_tree(d,j,multiply(m,inverse(d.world[j])));
}
static void aim(Document &d,int root,int child,V destination){
  V p=pos(d.world[root]);Matrix t=identity();t[12]=p[0];t[13]=p[1];t[14]=p[2];
  auto r=between(sub(pos(d.world[child]),p),sub(destination,p));
  set_world(d,root,multiply(multiply(t,multiply(r,inverse(t))),d.world[root]));
}
Json Document::ik_pose(int index) const {
  Json h=ik.at(index);if(!h.contains("keys")||h["keys"].empty())return h;
  auto keys=h["keys"];Json a=keys.front(),b=a;
  for(auto &k:keys){if(k["frame"].get<float>()<=frame)a=k;if(k["frame"].get<float>()>=frame){b=k;break;}b=k;}
  float t=a["frame"]==b["frame"]?0:std::clamp((frame-a["frame"].get<float>())/(b["frame"].get<float>()-a["frame"].get<float>()),0.f,1.f);
  for(auto field:{"target","pole"}){V v=a[field],w=b[field];h[field]=add(v,mul(sub(w,v),t));}h["enabled"]=a["enabled"];return h;
}
static void key_handle(Json &h,const Json &pose,int frame){
  Json key={{"frame",frame},{"target",pose["target"]},{"pole",pose["pole"]},{"enabled",pose["enabled"]}};
  if(!h.contains("keys"))h["keys"]=Json::array();auto &keys=h["keys"];for(auto &k:keys)if(k["frame"]==frame){k=key;return;}keys.push_back(key);std::sort(keys.begin(),keys.end(),[](auto &a,auto &b){return a["frame"].template get<int>()<b["frame"].template get<int>();});
}
void Document::validate_controls() const {
  auto joint=[&](int j){if(j<0||j>=int(joints.size()))throw std::runtime_error("Invalid control joint");};
  auto vector=[](const Json &v){auto a=v.get<V>();for(float x:a)if(!std::isfinite(x)||std::abs(x)>10000)throw std::runtime_error("Invalid control vector");};
  std::vector<std::vector<int>> deps(joints.size());
  for(int j=0;j<int(joints.size());j++)if(joints[j].parent>=0)deps[j].push_back(joints[j].parent);
  for(auto &c:constraints){int s=c.at("source"),t=c.at("joint");joint(s);joint(t);std::string type=c.at("type");if(type!="point"&&type!="orient")throw std::runtime_error("Unknown constraint");deps[t].push_back(s);for(float x:c.at("offset").get<Matrix>())if(!std::isfinite(x)||std::abs(x)>10000)throw std::runtime_error("Invalid constraint offset");}
  std::vector<int> mark(joints.size());std::function<void(int)> visit=[&](int j){if(mark[j]==1)throw std::runtime_error("Constraint dependency cycle");if(mark[j]==2)return;mark[j]=1;for(int s:deps[j])visit(s);mark[j]=2;};for(int j=0;j<int(joints.size());j++)visit(j);
  std::vector<int> controlled(joints.size());
  for(auto &h:ik){int a=h.at("root"),b=h.at("mid"),c=h.at("tip");joint(a);joint(b);joint(c);if(joints[b].parent!=a||joints[c].parent!=b)throw std::runtime_error("IK requires a three joint chain");for(int j:{a,b})if(controlled[j]++)throw std::runtime_error("Overlapping IK chains");vector(h.at("target"));vector(h.at("pole"));h.at("enabled").get<bool>();int previous=0;for(auto &k:h.value("keys",Json::array())){int f=k.at("frame");if(f<=previous||f>end)throw std::runtime_error("Invalid IK key frame");previous=f;vector(k.at("target"));vector(k.at("pole"));k.at("enabled").get<bool>();}}
  // Reject ambiguous evaluation feedback rather than silently evaluating a constraint
  // from an FK snapshot and then changing its source in the IK phase.
  for(auto &h:ik){bool enabled=h.at("enabled");for(auto &k:h.value("keys",Json::array()))enabled|=k.at("enabled").get<bool>();if(!enabled)continue;int root=h.at("root");auto below=[&](int j){while(j>=0){if(j==root)return true;j=joints[j].parent;}return false;};for(auto &c:constraints){int source=c.at("source"),target=c.at("joint");if(below(source)||(below(target)&&(target!=root||c.at("type")=="orient")))throw std::runtime_error("Constraint and IK control dependencies overlap");}}
  if(active_layer< -1||active_layer>=int(layers.size()))throw std::runtime_error("Invalid active layer");
  for(auto &l:layers){float w=l.at("weight");std::string m=l.at("mode");if(!std::isfinite(w)||w<0||w>1||(m!="additive"&&m!="override"))throw std::runtime_error("Invalid layer");}
}
void Document::evaluate_controls(){
  std::vector<int> done(joints.size());
  std::function<void(int)> visit=[&](int j){if(done[j])return;if(joints[j].parent>=0)visit(joints[j].parent);for(auto &c:constraints)if(c.at("joint")==j){int s=c.at("source");visit(s);auto m=world[j];auto offset=c.at("offset").get<Matrix>();if(c.at("type")=="point"){V p=add(pos(world[s]),pos(offset));for(int a=0;a<3;a++)m[12+a]=p[a];}else{auto r=multiply(rotation(world[s]),offset);for(int a=0;a<3;a++){float scale=length({m[a*4],m[a*4+1],m[a*4+2]});for(int b=0;b<3;b++)m[a*4+b]=r[a*4+b]*scale;}}set_world(*this,j,m);}done[j]=1;};
  for(int j=0;j<int(joints.size());j++)visit(j);
  for(int index=0;index<int(ik.size());index++){auto h=ik_pose(index);if(h.value("enabled",true)){
    int a=h.at("root"),b=h.at("mid"),c=h.at("tip");V p=pos(world[a]),q=pos(world[b]),r=pos(world[c]),target=h.at("target"),pole=h.at("pole");
    float l1=length(sub(q,p)),l2=length(sub(r,q));if(l1<1e-6f||l2<1e-6f)continue;
    V axis=unit(sub(target,p));float distance=std::clamp(length(sub(target,p)),std::abs(l1-l2)+1e-5f,l1+l2-1e-5f);
    V bend=sub(sub(pole,p),mul(axis,dot(sub(pole,p),axis)));
    if(length(bend)<1e-6f)bend=cross(axis,std::abs(axis[1])<.9f?V{0,1,0}:V{0,0,1});bend=unit(bend);
    float along=(l1*l1-l2*l2+distance*distance)/(2*distance),height=std::sqrt(std::max(0.f,l1*l1-along*along));
    V elbow=add(p,add(mul(axis,along),mul(bend,height)));aim(*this,a,b,elbow);aim(*this,b,c,add(p,mul(axis,distance)));
  }}
}
Channel &Document::editable(int j,int c){auto &ch=active_layer<0?joints[j].channels[c]:layer_channels.at(active_layer).at(j)[c];if(active_layer>=0)ch.authored=true;return ch;}
const Channel &Document::curve(int j,int c) const{return active_layer<0?joints[j].channels[c]:layer_channels.at(active_layer).at(j)[c];}
float Document::layer_value_for_pose(int j,int c,float composed) const {
  if(active_layer<0)return composed;
  Document probe=*this;probe.solved.clear();probe.draft.erase({j,c});if(c<6)probe.joints[j].localRules[c]={};auto &ch=probe.editable(j,c);ch.keys.clear();ch.value=0;float zero=probe.posed(j,c);ch.value=1;float influence=probe.posed(j,c)-zero;
  if(std::abs(influence)<1e-7f)throw std::runtime_error("Active layer has no influence: unmute it and increase its weight");
  return (composed-zero)/influence;
}
std::array<float,3> Document::constraint_offset(int index) const {
  auto &c=constraints.at(index);auto m=c.at("offset").get<Matrix>();if(c.at("type")=="point")return pos(m);
  float y=std::asin(std::clamp(-m[2],-1.f,1.f)),x,z;
  if(std::abs(std::cos(y))>1e-5f){x=std::atan2(m[6],m[10]);z=std::atan2(m[1],m[0]);}else{x=std::atan2(-m[9],m[5]);z=0;}
  return {x*57.295779513f,y*57.295779513f,z*57.295779513f};
}
bool Document::control_command(const Json &cmd){
  std::string op=cmd.at("op");
  if(op=="ikCreate"){
    int tip=cmd.at("tip");if(tip<0||tip>=int(joints.size()))throw std::runtime_error("Invalid IK tip");int mid=joints[tip].parent,root=mid<0?-1:joints[mid].parent;if(root<0)throw std::runtime_error("Select hand or foot with two parents");
    ik.push_back({{"root",root},{"mid",mid},{"tip",tip},{"target",pos(world[tip])},{"pole",add(pos(world[mid]),V{0,0,1})},{"enabled",true}});
  }else if(op=="ikSet"){
    int index=cmd.at("index");auto pose=ik_pose(index);auto &h=ik.at(index);for(auto k:{"target","pole","enabled"})if(cmd.contains(k))pose[k]=h[k]=cmd[k];if(h.contains("keys")&&!h["keys"].empty())key_handle(h,pose,int(std::round(frame)));
  }else if(op=="ikKey"){
    int index=cmd.at("index");auto pose=ik_pose(index);key_handle(ik.at(index),pose,int(std::round(frame)));
  }else if(op=="constraintCreate"){
    int s=cmd.at("source"),t=cmd.at("joint");if(s<0||t<0||s>=int(world.size())||t>=int(world.size()))throw std::runtime_error("Invalid constraint joint");std::string type=cmd.at("type");auto offset=identity();if(cmd.value("maintainOffset",true)){if(type=="point"){V p=sub(pos(world[t]),pos(world[s]));for(int i=0;i<3;i++)offset[12+i]=p[i];}else offset=multiply(inverse(rotation(world[s])),rotation(world[t]));}
    constraints.push_back({{"source",s},{"joint",t},{"type",type},{"offset",offset}});
  }else if(op=="constraintOffset"){
    auto &c=constraints.at(cmd.at("index").get<int>());V v=cmd.at("value");for(float x:v)validate_value(x,0);Matrix m=identity();if(c.at("type")=="point"){for(int a=0;a<3;a++)m[12+a]=v[a];}else m=trs({0,0,0,v[0],v[1],v[2],1,1,1});c["offset"]=m;
  }else if(op=="constraintSet"){
    auto &c=constraints.at(cmd.at("index").get<int>());if(cmd.contains("offset"))c["offset"]=cmd["offset"];
  }else if(op=="constraintRemove"){int i=cmd.at("index");if(i<0||i>=int(constraints.size()))throw std::runtime_error("Invalid constraint index");constraints.erase(i);}
  else if(op=="layerCreate"){
    layers.push_back({{"name",cmd.value("name",std::string("Animation ")+std::to_string(layers.size()+1))},{"weight",1.f},{"mute",false},{"mode",cmd.value("mode",std::string("additive"))}});layer_channels.emplace_back(joints.size());active_layer=int(layers.size())-1;
  }else if(op=="layerSelect")active_layer=cmd.at("index");
  else if(op=="layerSet"){auto &l=layers.at(cmd.at("index").get<int>());for(auto k:{"weight","mute","mode","name"})if(cmd.contains(k))l[k]=cmd[k];}
  else return false;
  validate_controls();evaluate_scene();return true;
}
} // namespace studio

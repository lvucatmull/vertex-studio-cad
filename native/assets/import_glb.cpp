#include "asset_data.hpp"
#include "../core/imports.hpp"
#include "cgltf.h"
#include <filesystem>
#include <cctype>
#include <algorithm>
#include <functional>
namespace studio {
namespace {
std::array<float,9> channel_trs(Matrix m){
 std::array<float,9> v{m[12],m[13],m[14],0,0,0,1,1,1};
 for(int c=0;c<3;c++){v[6+c]=std::hypot(m[c*4],m[c*4+1],m[c*4+2]);if(v[6+c]<.01f||v[6+c]>100)throw std::runtime_error("Imported scale outside editable range");for(int r=0;r<3;r++)m[c*4+r]/=v[6+c];}
 float y=std::asin(std::clamp(-m[2],-1.f,1.f)),x,z;
 if(std::abs(std::cos(y))>1e-5f){x=std::atan2(m[6],m[10]);z=std::atan2(m[1],m[0]);}else{x=std::atan2(-m[9],m[5]);z=0;}
 v[3]=x*57.295779513f;v[4]=y*57.295779513f;v[5]=z*57.295779513f;
 auto rebuilt=trs(v);for(int a=0;a<16;a++)if(std::abs(rebuilt[a]-m[a]*(a%4<3&&a/4<3?v[6+a/4]:1))>2e-4f)throw std::runtime_error("Imported shear or reflected scale is not editable");return v;
}
std::array<float,4> sample(const cgltf_animation_sampler &s,float time,int width,bool rotation){
 if(!s.input||!s.output||!s.input->count)throw std::runtime_error("Invalid animation sampler");
 size_t lo=0;float t0=0,t1=0;cgltf_accessor_read_float(s.input,0,&t0,1);
 while(lo+1<s.input->count){cgltf_accessor_read_float(s.input,lo+1,&t1,1);if(time<t1)break;lo++;t0=t1;}
 size_t hi=std::min(lo+1,s.input->count-1);cgltf_accessor_read_float(s.input,hi,&t1,1);
 float u=hi==lo||time<=t0?0:std::clamp((time-t0)/(t1-t0),0.f,1.f);std::array<float,4>a{},b{},out{};
 bool cubic=s.interpolation==cgltf_interpolation_type_cubic_spline;
 if(!cgltf_accessor_read_float(s.output,lo*(cubic?3:1)+(cubic?1:0),a.data(),width)||!cgltf_accessor_read_float(s.output,hi*(cubic?3:1)+(cubic?1:0),b.data(),width))throw std::runtime_error("Invalid animation output");
 if(s.interpolation==cgltf_interpolation_type_step)u=0;
 if(cubic){std::array<float,4>ta{},tb{};cgltf_accessor_read_float(s.output,lo*3+2,ta.data(),width);cgltf_accessor_read_float(s.output,hi*3,tb.data(),width);for(int c=0;c<width;c++)out[c]=(2*u*u*u-3*u*u+1)*a[c]+(u*u*u-2*u*u+u)*(t1-t0)*ta[c]+(-2*u*u*u+3*u*u)*b[c]+(u*u*u-u*u)*(t1-t0)*tb[c];}
 else if(rotation){float dot=0;for(int c=0;c<4;c++)dot+=a[c]*b[c];if(dot<0){for(auto &v:b)v=-v;dot=-dot;}float wa=1-u,wb=u;if(dot<.9995f){float theta=std::acos(std::clamp(dot,-1.f,1.f));wa=std::sin((1-u)*theta)/std::sin(theta);wb=std::sin(u*theta)/std::sin(theta);}for(int c=0;c<4;c++)out[c]=wa*a[c]+wb*b[c];}
 else for(int c=0;c<width;c++)out[c]=a[c]+u*(b[c]-a[c]);
 if(rotation){float len=0;for(auto v:out)len+=v*v;if(len<1e-12f)throw std::runtime_error("Invalid animation quaternion");for(auto &v:out)v/=std::sqrt(len);}return out;
}
Matrix quaternion_trs(std::array<float,3> t,std::array<float,4> q,std::array<float,3> s){
 float x=q[0],y=q[1],z=q[2],w=q[3];Matrix m={1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w),0,2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w),0,2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y),0,t[0],t[1],t[2],1};for(int c=0;c<3;c++)for(int r=0;r<3;r++)m[c*4+r]*=s[c];return m;
}
}
Json inspect_glb_clips(const std::vector<unsigned char>&bytes){
 if(bytes.empty()||bytes.size()>8*1024*1024)throw std::runtime_error("Choose a GLB file up to 8 MB");
 cgltf_options options{};cgltf_data *raw=nullptr;
 if(cgltf_parse(&options,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)throw std::runtime_error("Invalid GLB file");
 struct Guard{cgltf_data *p;~Guard(){cgltf_free(p);}}guard{raw};
 if(raw->file_type!=cgltf_file_type_glb||raw->buffers_count!=1||raw->buffers[0].uri||raw->extensions_used_count)throw std::runtime_error("Only self-contained GLB 2.0 buffers without extensions are supported");
 if(cgltf_load_buffers(&options,raw,nullptr)!=cgltf_result_success||cgltf_validate(raw)!=cgltf_result_success)throw std::runtime_error("Invalid GLB buffers or accessors");
 Json clips=Json::array();for(size_t i=0;i<raw->animations_count;i++){
  auto &a=raw->animations[i];float duration=0;
  for(size_t c=0;c<a.channels_count;c++){auto *input=a.channels[c].sampler->input;float prior=-1;for(size_t k=0;k<input->count;k++){float t;if(!cgltf_accessor_read_float(input,k,&t,1)||!std::isfinite(t)||t<0||t<=prior)throw std::runtime_error("Invalid animation times");prior=t;duration=std::max(duration,t);}}
  clips.push_back({{"index",i},{"name",a.name?a.name:""},{"duration",duration}});
 }return clips;
}
Json parse_static_glb(const std::vector<unsigned char> &bytes,const std::string &name,int fps,bool matte_conversion,int clip_index){
 if(bytes.empty()||bytes.size()>8*1024*1024)throw std::runtime_error("Choose a GLB file up to 8 MB");
 cgltf_options options{};cgltf_data *raw=nullptr;
 if(cgltf_parse(&options,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)throw std::runtime_error("Invalid GLB file");
 struct Guard{cgltf_data *p;~Guard(){cgltf_free(p);}}guard{raw};
 if(raw->file_type!=cgltf_file_type_glb||raw->buffers_count!=1||raw->buffers[0].uri||raw->extensions_used_count)throw std::runtime_error("Only self-contained GLB 2.0 buffers without extensions are supported");
 if(fps<1||fps>60)throw std::runtime_error("Invalid import FPS");
 if(raw->animations_count>1&&clip_index<0)throw std::runtime_error("Choose a source animation clip");
 if(clip_index>=int(raw->animations_count)||clip_index < -1)throw std::runtime_error("Invalid source clip index");
 if(raw->skins_count){bool used=false;for(size_t i=0;i<raw->nodes_count;i++)used|=raw->nodes[i].skin!=nullptr;if(!used)throw std::runtime_error("GLB skin is not attached to a mesh node");}
 if(raw->cameras_count||raw->lights_count)throw std::runtime_error("Import mesh-only GLB files; source cameras and lights are not supported");
 if(cgltf_load_buffers(&options,raw,nullptr)!=cgltf_result_success||cgltf_validate(raw)!=cgltf_result_success)throw std::runtime_error("Invalid GLB buffers or accessors");
 std::string label=std::filesystem::path(name).stem().string();for(auto &c:label)if(!std::isalnum(static_cast<unsigned char>(c))&&c!='_'&&c!='-')c='_';if(label.empty())label="Imported";if(label.size()>96)label.resize(96);
 Json result={{"name",label},{"positions",Json::array()},{"normals",Json::array()},{"indices",Json::array()},{"colors",Json::array()}};
 // Only nodes in the active scene participate; orphan meshes are not imported.
 auto active=[&](cgltf_node *node){auto scene=raw->scene?raw->scene:(raw->scenes_count?raw->scenes:nullptr);if(!scene)return false;while(node->parent)node=node->parent;for(size_t i=0;i<scene->nodes_count;i++)if(scene->nodes[i]==node)return true;return false;};
 bool rigged=raw->skins_count||raw->animations_count;
 std::vector<cgltf_node*> nodes;
 if(rigged){
  std::function<void(cgltf_node*)> visit=[&](cgltf_node*n){if(nodes.size()>=256)throw std::runtime_error("Import limit: 256 transform nodes");nodes.push_back(n);for(size_t i=0;i<n->children_count;i++)visit(n->children[i]);};
  auto scene=raw->scene?raw->scene:(raw->scenes_count?raw->scenes:nullptr);if(!scene)throw std::runtime_error("GLB needs an active scene");for(size_t i=0;i<scene->nodes_count;i++)visit(scene->nodes[i]);
  result["rig"]=Json::array();result["owners"]=Json::array();result["weights"]=Json::array();
  for(auto*n:nodes){Matrix bind;cgltf_node_transform_local(n,bind.data());auto parent=std::find(nodes.begin(),nodes.end(),n->parent);result["rig"].push_back({{"name",std::to_string(result["rig"].size())+"_"+(n->name?n->name:"Node")},{"parent",parent==nodes.end()?-1:int(parent-nodes.begin())},{"bind",bind}});}
 }
 auto node_index=[&](cgltf_node*n){auto it=std::find(nodes.begin(),nodes.end(),n);if(it==nodes.end())throw std::runtime_error("Skin joint or animation target outside active scene");return int(it-nodes.begin());};
 for(size_t ni=0;ni<raw->nodes_count;ni++){
  auto &node=raw->nodes[ni];if(!node.mesh||!active(&node))continue;
  Matrix world;cgltf_node_transform_world(&node,world.data());auto inv=inverse(world);
  float determinant=world[0]*(world[5]*world[10]-world[9]*world[6])-world[4]*(world[1]*world[10]-world[9]*world[2])+world[8]*(world[1]*world[6]-world[5]*world[2]);
  if(rigged&&!node.skin)result["rig"][node_index(&node)]["inverseBind"]=inv;
  if(rigged&&node.skin)for(size_t k=0;k<node.skin->joints_count;k++){
   Matrix ib=identity();if(node.skin->inverse_bind_matrices&&!cgltf_accessor_read_float(node.skin->inverse_bind_matrices,k,ib.data(),16))throw std::runtime_error("Invalid inverse bind accessor");
   ib=multiply(ib,inv);auto &entry=result["rig"][node_index(node.skin->joints[k])];
   if(entry.contains("inverseBind")){auto prior=entry["inverseBind"].get<Matrix>();for(int a=0;a<16;a++)if(std::abs(prior[a]-ib[a])>1e-5f)throw std::runtime_error("Shared joint with incompatible inverse binds is not supported");}entry["inverseBind"]=ib;
  }
  for(size_t pi=0;pi<node.mesh->primitives_count;pi++){
   auto &primitive=node.mesh->primitives[pi];if(primitive.type!=cgltf_primitive_type_triangles||primitive.targets_count)throw std::runtime_error("Only triangle meshes without morph targets are supported");
   std::array<float,3> color{1,1,1};if(auto *m=primitive.material){if(m->alpha_mode!=cgltf_alpha_mode_opaque||m->pbr_metallic_roughness.base_color_texture.texture||m->normal_texture.texture||m->emissive_texture.texture||m->occlusion_texture.texture||m->pbr_metallic_roughness.metallic_roughness_texture.texture)throw std::runtime_error("Import supports opaque base-color factors; texture maps and transparency are not supported");if(m->has_pbr_metallic_roughness&&(m->pbr_metallic_roughness.metallic_factor!=0||m->pbr_metallic_roughness.roughness_factor!=1)){if(!matte_conversion)throw std::runtime_error("PBR material requires Convert PBR factors to matte in Import Options");result["materialConversion"]="Metallic/roughness factors converted to matte base color";}for(int a=0;a<3;a++){if(m->emissive_factor[a]!=0)throw std::runtime_error("Emissive materials are not supported");color[a]=m->pbr_metallic_roughness.base_color_factor[a];}}
   const cgltf_accessor *positions=nullptr,*normals=nullptr,*joints=nullptr,*weights=nullptr;for(size_t a=0;a<primitive.attributes_count;a++){auto &at=primitive.attributes[a];if(at.type==cgltf_attribute_type_color)throw std::runtime_error("Vertex colors are not supported");if(at.type==cgltf_attribute_type_joints){if(at.index!=0)throw std::runtime_error("Only four influences per vertex are supported");joints=at.data;}if(at.type==cgltf_attribute_type_weights){if(at.index!=0)throw std::runtime_error("Only four influences per vertex are supported");weights=at.data;}if(at.type==cgltf_attribute_type_position)positions=at.data;if(at.type==cgltf_attribute_type_normal)normals=at.data;}
   if(!positions||positions->type!=cgltf_type_vec3||(normals&&normals->count!=positions->count))throw std::runtime_error("Invalid GLB positions or normals");
   if(node.skin&&(!joints||!weights||joints->type!=cgltf_type_vec4||weights->type!=cgltf_type_vec4||joints->count!=positions->count||weights->count!=positions->count))throw std::runtime_error("Invalid JOINTS_0 or WEIGHTS_0");
   size_t count=primitive.indices?primitive.indices->count:positions->count;if(!count||count%3)throw std::runtime_error("Incomplete GLB triangles");
   // Expand triangles so each primitive retains its own material and flat normals
   // when normals are absent. Authored normals use the inverse transpose.
   if(result["positions"].size()/3+count>65536)throw std::runtime_error("Import limit: 65536 expanded vertices");
   for(size_t i=0;i<count;i+=3){
    std::array<std::array<float,3>,3> p{},n{};std::array<std::array<int,4>,3> owners{};std::array<std::array<float,4>,3> ws{};
    for(int k=0;k<3;k++){size_t id=primitive.indices?cgltf_accessor_read_index(primitive.indices,i+k):i+k;if(id>=positions->count)throw std::runtime_error("GLB index out of range");if(!cgltf_accessor_read_float(positions,id,p[k].data(),3))throw std::runtime_error("Invalid GLB position accessor");p[k]=point(world,p[k]);if(rigged){owners[k]={node_index(&node)+1,0,0,0};ws[k]={1,0,0,0};if(node.skin){cgltf_uint ids[4];if(!cgltf_accessor_read_uint(joints,id,ids,4)||!cgltf_accessor_read_float(weights,id,ws[k].data(),4))throw std::runtime_error("Invalid skin accessor");for(int a=0;a<4;a++){if(ids[a]>=node.skin->joints_count)throw std::runtime_error("Skin joint index out of range");owners[k][a]=node_index(node.skin->joints[ids[a]])+1;}}}if(normals){std::array<float,3> v{};if(!cgltf_accessor_read_float(normals,id,v.data(),3))throw std::runtime_error("Invalid GLB normal accessor");for(int a=0;a<3;a++)n[k][a]=inv[a*4]*v[0]+inv[a*4+1]*v[1]+inv[a*4+2]*v[2];}}
    if(!normals){std::array<float,3> u{},v{};for(int a=0;a<3;a++){u[a]=p[1][a]-p[0][a];v[a]=p[2][a]-p[0][a];}n[0]={u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};n[1]=n[2]=n[0];}
    if(determinant<0){std::swap(p[1],p[2]);std::swap(n[1],n[2]);std::swap(owners[1],owners[2]);std::swap(ws[1],ws[2]);if(!normals)for(auto &v:n)for(float &a:v)a=-a;}
    for(int k=0;k<3;k++){if(rigged){result["owners"].push_back(owners[k]);result["weights"].push_back(ws[k]);}float len=std::sqrt(n[k][0]*n[k][0]+n[k][1]*n[k][1]+n[k][2]*n[k][2]);if(len<1e-8)throw std::runtime_error("Degenerate GLB triangle or normal");result["indices"].push_back(result["positions"].size()/3);for(int a=0;a<3;a++){result["positions"].push_back(p[k][a]);result["normals"].push_back(n[k][a]/len);}}
    for(float c:color)result["colors"].push_back(c);
   }
  }
 }
 if(raw->animations_count){
  auto &animation=raw->animations[clip_index<0?0:clip_index];float duration=0;
  for(size_t c=0;c<animation.channels_count;c++){auto &ch=animation.channels[c];node_index(ch.target_node);if(ch.target_path!=cgltf_animation_path_type_translation&&ch.target_path!=cgltf_animation_path_type_rotation&&ch.target_path!=cgltf_animation_path_type_scale)throw std::runtime_error("Only TRS animation is supported");if(ch.target_node->has_matrix)throw std::runtime_error("Animated matrix nodes must be exported as TRS");auto &sam=*ch.sampler;float prior=-1;for(size_t k=0;k<sam.input->count;k++){float t;if(!cgltf_accessor_read_float(sam.input,k,&t,1)||!std::isfinite(t)||t<0||t<=prior)throw std::runtime_error("Invalid animation times");prior=t;duration=std::max(duration,t);}}
  int frames=int(std::ceil(duration*fps))+1;if(frames>2400)throw std::runtime_error("Animation exceeds 2400 frames");
  Document stub;auto js=imported_joints(result,0);stub.initialize(js);auto saved=stub.save()["joints"];Json channels=Json::array();for(auto &j:saved)channels.push_back(j["channels"]);
  for(size_t ni=0;ni<nodes.size();ni++){
   auto *node=nodes[ni];bool animated=false;for(size_t c=0;c<animation.channels_count;c++)animated|=animation.channels[c].target_node==node;if(!animated)continue;
   std::array<float,9> previous{};
   for(int f=1;f<=frames;f++){
    std::array<float,3> t{node->translation[0],node->translation[1],node->translation[2]},sc{node->scale[0],node->scale[1],node->scale[2]};std::array<float,4> q{node->rotation[0],node->rotation[1],node->rotation[2],node->rotation[3]};
    for(size_t c=0;c<animation.channels_count;c++){auto &ch=animation.channels[c];if(ch.target_node!=node)continue;auto value=sample(*ch.sampler,float(f-1)/fps,ch.target_path==cgltf_animation_path_type_rotation?4:3,ch.target_path==cgltf_animation_path_type_rotation);if(ch.target_path==cgltf_animation_path_type_rotation)q=value;else for(int a=0;a<3;a++)(ch.target_path==cgltf_animation_path_type_translation?t:sc)[a]=value[a];}
    auto values=channel_trs(multiply(inverse(js[ni+1].bind),quaternion_trs(t,q,sc)));
    for(int c=0;c<9;c++){if(f>1&&c>=3&&c<6){while(values[c]-previous[c]>180)values[c]-=360;while(values[c]-previous[c]<-180)values[c]+=360;}channels[ni+1][c]["keys"].push_back({{"frame",f},{"value",values[c]},{"mode","linear"}});}previous=values;
   }
  }
  result["animationChannels"]=channels;result["animationEnd"]=frames;result["sourceClip"]=animation.name?animation.name:"Animation";result["sampleFps"]=fps;result["sourceClipIndex"]=clip_index<0?0:clip_index;
 }
 std::array<float,3> lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};for(size_t i=0;i<result["positions"].size();i++){float v=result["positions"][i];lo[i%3]=std::min(lo[i%3],v);hi[i%3]=std::max(hi[i%3],v);}std::array<float,3> pivot;for(int a=0;a<3;a++)pivot[a]=(lo[a]+hi[a])*.5f;result["pivot"]=pivot;
 validate_imports(Json::array({result}),{});return result;
}
}

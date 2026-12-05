#include "raytrace.hpp"
#include "rendering.hpp"
#include <algorithm>
#include <chrono>
#include <numeric>
#ifndef __EMSCRIPTEN__
#include <thread>
#include <atomic>
#endif
namespace studio {
namespace {
Vector3 add(Vector3 a,Vector3 b){for(int k=0;k<3;k++)a[k]+=b[k];return a;}
Vector3 sub(Vector3 a,Vector3 b){for(int k=0;k<3;k++)a[k]-=b[k];return a;}
Vector3 mul(Vector3 a,float s){for(float &v:a)v*=s;return a;}
float dot(Vector3 a,Vector3 b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
Vector3 cross(Vector3 a,Vector3 b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
Vector3 unit(Vector3 a){return mul(a,1/std::max(1e-12f,std::sqrt(dot(a,a))));}
Vector3 unproject(const Matrix &m,float x,float y,float z){float w=m[3]*x+m[7]*y+m[11]*z+m[15];return mul(point(m,{x,y,z}),1/w);}
}
RayScene::RayScene(std::span<const float> p,std::span<const float> n,std::span<const unsigned> ids){
 if(p.size()%3||n.size()!=p.size()||ids.size()%3)throw std::runtime_error("Invalid ray mesh");
 for(size_t i=0;i<ids.size();i+=3){Face f;Vector3 v[3];for(int j=0;j<3;j++){if(ids[i+j]*3+2>=p.size())throw std::runtime_error("Invalid ray index");for(int k=0;k<3;k++){v[j][k]=p[ids[i+j]*3+k];f.n[j][k]=n[ids[i+j]*3+k];}}
 f.a=v[0];f.e1=sub(v[1],v[0]);f.e2=sub(v[2],v[0]);f.id=int(i/3);
 for(int k=0;k<3;k++){f.lo[k]=std::min({v[0][k],v[1][k],v[2][k]})-1e-5f;f.hi[k]=std::max({v[0][k],v[1][k],v[2][k]})+1e-5f;f.center[k]=(v[0][k]+v[1][k]+v[2][k])/3;}faces_.push_back(f);}
 if(!faces_.empty())build(0,int(faces_.size()));
}
int RayScene::build(int first,int count){Node n;n.first=first;n.count=count;n.lo=faces_[first].lo;n.hi=faces_[first].hi;for(int i=first;i<first+count;i++)for(int k=0;k<3;k++){n.lo[k]=std::min(n.lo[k],faces_[i].lo[k]);n.hi[k]=std::max(n.hi[k],faces_[i].hi[k]);}int id=int(nodes_.size());nodes_.push_back(n);if(count<=6)return id;int a=0;for(int k=1;k<3;k++)if(n.hi[k]-n.lo[k]>n.hi[a]-n.lo[a])a=k;int mid=first+count/2;std::nth_element(faces_.begin()+first,faces_.begin()+mid,faces_.begin()+first+count,[&](auto &x,auto &y){return x.center[a]<y.center[a];});int l=build(first,count/2),r=build(mid,count-count/2);nodes_[id].left=l;nodes_[id].right=r;return id;}
bool RayScene::intersect(const Ray &ray,RayHit &hit,bool any) const {
 if(nodes_.empty())return false;int stack[128],size=1;stack[0]=0;bool found=false;
 while(size){auto &n=nodes_[stack[--size]];float lo=0,hi=hit.distance;bool valid=true;for(int k=0;k<3;k++){float d=ray.direction[k],o=ray.origin[k];if(std::abs(d)<1e-10f){if(o<n.lo[k]||o>n.hi[k])valid=false;}else{float a=(n.lo[k]-o)/d,b=(n.hi[k]-o)/d;lo=std::max(lo,std::min(a,b));hi=std::min(hi,std::max(a,b));}}if(!valid||hi<lo)continue;
 if(n.left>=0){stack[size++]=n.left;stack[size++]=n.right;continue;}
 for(int i=n.first;i<n.first+n.count;i++){auto &f=faces_[i];auto h=cross(ray.direction,f.e2);float det=dot(f.e1,h);if(std::abs(det)<1e-9f)continue;float inv=1/det;auto s=sub(ray.origin,f.a);float u=inv*dot(s,h);if(u<0||u>1)continue;auto q=cross(s,f.e1);float v=inv*dot(ray.direction,q),t=inv*dot(f.e2,q);if(v<0||u+v>1||t<.0002f||t>=hit.distance)continue;found=true;hit.distance=t;hit.triangle=f.id;hit.u=u;hit.v=v;if(any)return true;hit.position=add(ray.origin,mul(ray.direction,t));hit.normal=unit(add(mul(f.n[0],1-u-v),add(mul(f.n[1],u),mul(f.n[2],v))));if(dot(hit.normal,ray.direction)>0)hit.normal=mul(hit.normal,-1);}
 }return found;
}

std::array<float,2> ray_sample(int samples,int index){
 const std::array<std::array<float,2>,16> offsets{{{.375f,.125f},{.875f,.375f},{.125f,.625f},{.625f,.875f},{.25f,.25f},{.75f,.75f},{.25f,.75f},{.75f,.25f},{.125f,.125f},{.625f,.375f},{.375f,.625f},{.875f,.875f},{.5f,.125f},{.125f,.5f},{.875f,.5f},{.5f,.875f}}};
 return samples==1?std::array<float,2>{.5f,.5f}:offsets.at(index);
}

RayAppearance::RayAppearance(const Json& s):background(s.value("backgroundColor",Vector3{24/255.f,30/255.f,38/255.f})),ground(s.value("groundColor",Vector3{.43f,.43f,.43f})),reflection(s.value("groundReflection",.08f)),ranges(s.value("surfaceRanges",Json::array())){}
bool RayAppearance::albedo(int triangle,Vector3& color) const {for(const auto& r:ranges)if(triangle>=r.at("firstTriangle").get<int>()&&triangle<=r.at("lastTriangle").get<int>()){color=r.at("color").get<Vector3>();return true;}return false;}

void RayScene::pack(std::vector<float>& faces,std::vector<float>& nodes,std::span<const unsigned> ids,std::span<const std::array<float,2>> uv,const Json& settings) const {
 RayAppearance appearance(settings);
 auto vec=[](std::vector<float>& dst,Vector3 v,float w=0){dst.insert(dst.end(),{v[0],v[1],v[2],w});};
 for(auto &f:faces_){Vector3 color{};bool override=appearance.albedo(f.id,color);vec(faces,f.a,override?1.f:0.f);vec(faces,f.e1,color[0]);vec(faces,f.e2,color[1]);for(int j=0;j<3;j++)vec(faces,f.n[j],j==0?color[2]:0.f);for(int j=0;j<3;j++){auto id=ids[f.id*3+j];auto t=uv.size()>id?uv[id]:std::array<float,2>{0,0};faces.insert(faces.end(),{t[0],t[1]});}faces.insert(faces.end(),{uv.size()==0?0.f:1.f,0});}
 for(auto &n:nodes_){vec(nodes,n.lo,float(n.first));vec(nodes,n.hi,float(n.count));nodes.insert(nodes.end(),{float(n.left),float(n.right),0,0});}
}
RayPacket ray_packet(const ViewCamera& c,std::span<const float> p,std::span<const float> n,std::span<const unsigned> ids,const Json& settings,const Json& lights,float floor,const RayOptions& o,std::span<const std::array<float,2>> uv){
 if(o.width<1||o.height<1||o.width>4096||o.height>4096||o.samples<1||o.samples>16||o.shadow_samples<1||o.shadow_samples>16)throw std::runtime_error("Invalid ray image options");
 if(!uv.empty()&&uv.size()!=p.size()/3)throw std::runtime_error("Invalid ray UVs");
 RayPacket packet;RayScene scene(p,n,ids);scene.pack(packet.faces,packet.nodes,ids,uv,settings);auto inv=inverse(c.matrix);packet.parameters.assign(inv.begin(),inv.end());
 auto texture=texture_pixels(settings);packet.texture.resize(texture.rgba.size()/4);for(size_t i=0;i<packet.texture.size();i++)packet.texture[i]=unsigned(texture.rgba[i*4])|(unsigned(texture.rgba[i*4+1])<<8)|(unsigned(texture.rgba[i*4+2])<<16)|(255u<<24);
 for(auto &l:lights)if(l.at("enabled").get<bool>()){auto v=l.at("vector").get<Vector3>(),col=l.at("color").get<Vector3>();packet.lights.insert(packet.lights.end(),{v[0],v[1],v[2],l.at("type")=="point"?1.f:0.f,col[0],col[1],col[2],l.at("intensity").get<float>()});}
 auto &q=packet.parameters;q.insert(q.end(),{float(o.width),float(o.height),float(o.samples),float(o.shadow_samples),floor,settings.at("ambient").get<float>(),settings.at("ground").get<bool>()?1.f:0.f,settings.at("shadows").get<bool>()?1.f:0.f,settings.at("mode")=="Textured"?1.f:0.f,float(texture.width),float(texture.height),o.reflections?1.f:0.f,float(packet.lights.size()/8),float(packet.faces.size()/32),float(packet.nodes.size()/12),0});for(int i=0;i<16;i++){auto t=ray_sample(o.samples,i);q.insert(q.end(),{t[0],t[1]});}RayAppearance appearance(settings);q.insert(q.end(),{appearance.background[0],appearance.background[1],appearance.background[2],appearance.reflection,appearance.ground[0],appearance.ground[1],appearance.ground[2],0});return packet;
}
RayImage raytrace(const ViewCamera &camera,std::span<const float> p,std::span<const float> n,std::span<const unsigned> ids,const Json &settings,const Json &lights,float floor,const RayOptions &o,std::span<const std::array<float,2>> uv){
 if(o.width<1||o.height<1||o.width>4096||o.height>4096||o.samples<1||o.samples>16||o.shadow_samples<1||o.shadow_samples>16)throw std::runtime_error("Invalid ray image options");
 auto start=std::chrono::steady_clock::now();RayScene scene(p,n,ids);auto inv=inverse(camera.matrix);
 struct Light{bool point;Vector3 vector,color;float power;};std::vector<Light> ls;for(auto &l:lights)if(l.at("enabled").get<bool>())ls.push_back({l.at("type")=="point",l.at("vector").get<Vector3>(),l.at("color").get<Vector3>(),l.at("intensity")});
 const RayAppearance appearance(settings);const auto background=appearance.background,groundColor=appearance.ground;float reflection=appearance.reflection;float ambient=settings.at("ambient");bool ground=settings.at("ground"),shadows=settings.at("shadows");
 auto shade=[&](Vector3 pos,Vector3 normal,Vector3 albedo){Vector3 c=mul(albedo,ambient);for(auto &l:ls){Vector3 delta=l.point?sub(l.vector,pos):mul(l.vector,-1);float distance=l.point?std::sqrt(dot(delta,delta)):1000;auto dir=unit(delta);auto u=unit(cross(dir,std::abs(dir[1])<.9f?Vector3{0,1,0}:Vector3{1,0,0})),v=cross(dir,u);float visible=0;
 for(int s=0;s<o.shadow_samples;s++){float angle=(s+.5f)*2.39996323f,radius=.018f*std::sqrt((s+.5f)/o.shadow_samples);auto raydir=unit(add(dir,add(mul(u,std::cos(angle)*radius),mul(v,std::sin(angle)*radius))));RayHit blocker;blocker.distance=distance-.003f;bool blocked=shadows&&scene.intersect({add(pos,mul(normal,.0015f)),raydir},blocker,true);if(!blocked)visible+=std::max(0.f,dot(normal,raydir));}
 float amount=l.power*visible/o.shadow_samples/(l.point?1+.12f*distance*distance:1);for(int k=0;k<3;k++)c[k]+=albedo[k]*l.color[k]*amount;}return c;};
 TexturePixels texture;bool textured=settings.at("mode")=="Textured";if(textured)texture=texture_pixels(settings);
 auto material=[&](const RayHit &h){Vector3 overrideColor;if(appearance.albedo(h.triangle,overrideColor))return overrideColor;if(!textured)return Vector3{145/255.f,178/255.f,195/255.f};std::array<float,2> coord{h.position[0],h.position[2]};if(uv.size()==p.size()/3){coord={0,0};float weights[]={1-h.u-h.v,h.u,h.v};for(int j=0;j<3;j++)for(int k=0;k<2;k++)coord[k]+=uv[ids[h.triangle*3+j]][k]*weights[j];}int x=int((coord[0]-std::floor(coord[0]))*texture.width)%texture.width,y=int((coord[1]-std::floor(coord[1]))*texture.height)%texture.height;int i=(y*texture.width+x)*4;return Vector3{texture.rgba[i]/255.f,texture.rgba[i+1]/255.f,texture.rgba[i+2]/255.f};};
 auto trace=[&](Ray ray){RayHit hit;bool mesh=scene.intersect(ray,hit);float t=ground&&ray.direction[1]<-1e-7f?(floor-ray.origin[1])/ray.direction[1]:-1;
 if(t>0&&(!mesh||t<hit.distance)){auto pos=add(ray.origin,mul(ray.direction,t));auto c=shade(pos,{0,1,0},groundColor);
 if(o.reflections){Ray reflected{add(pos,{0,.002f,0}),{ray.direction[0],-ray.direction[1],ray.direction[2]}};RayHit r;if(scene.intersect(reflected,r)){auto rc=shade(r.position,r.normal,material(r));c=add(mul(c,1-reflection),mul(rc,reflection));}}
 // An infinite receiver fades into the existing studio backdrop, with no stage edge.
 float fog=1-std::exp(-std::max(0.f,t-30)*.025f);return add(mul(c,1-fog),mul(background,fog));}
 if(mesh)return shade(hit.position,hit.normal,material(hit));return background;};
 RayImage image{o.width,o.height,std::vector<unsigned char>(size_t(o.width)*o.height*4),0};
 auto row=[&](int y){for(int x=0;x<o.width;x++){Vector3 c{};for(int s=0;s<o.samples;s++){auto jitter=ray_sample(o.samples,s);float nx=2*(x+jitter[0])/o.width-1,ny=1-2*(y+jitter[1])/o.height;auto near=unproject(inv,nx,ny,-1),far=unproject(inv,nx,ny,1);c=add(c,trace({near,unit(sub(far,near))}));}size_t i=(size_t(y)*o.width+x)*4;for(int k=0;k<3;k++)image.rgba[i+k]=static_cast<unsigned char>(std::clamp(c[k]/o.samples,0.f,1.f)*255+.5f);image.rgba[i+3]=255;}};
#ifndef __EMSCRIPTEN__
 std::atomic<int> next{0};std::vector<std::thread> threads;for(unsigned t=0;t<std::min(12u,std::max(1u,std::thread::hardware_concurrency()));t++)threads.emplace_back([&]{for(int y;(y=next.fetch_add(1))<o.height;)row(y);});for(auto &t:threads)t.join();
#else
 for(int y=0;y<o.height;y++)row(y);
#endif
 image.milliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return image;
}
}

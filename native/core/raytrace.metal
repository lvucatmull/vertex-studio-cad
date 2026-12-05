#include <metal_stdlib>
using namespace metal;
// Core image synthesis contract. All geometry/BVH/texture/sample data comes from ray_packet.
struct Hit {float t; int face; float2 uv; float3 position; float3 normal;};
struct RayKernel {
 device const float4 *faces,*nodes,*params,*lights; device const uint *texels; device uint *pixels;
float3 unit(float3 v){return v/max(1e-12,length(v));}
Hit intersect(float3 origin,float3 direction,float limit,bool anyHit){
 auto hit=Hit{limit,-1,float2(0),float3(0),float3(0)};
 if(params[7].z==0){return hit;}
 int stack[128];auto size=1;stack[0]=0;
 while(true){if(size==0){break;}size-=1;auto node=uint(stack[size])*3u;
  auto lower=nodes[node];auto upper=nodes[node+1u];auto lo=0.0;auto hi=hit.t;auto valid=true;
  for(auto k=0;k<3;k++){auto d=direction[k];auto o=origin[k];if(abs(d)<1e-10){if(o<lower[k]||o>upper[k]){valid=false;}}else{auto a=(lower[k]-o)/d;auto b=(upper[k]-o)/d;lo=max(lo,min(a,b));hi=min(hi,max(a,b));}}
  if(!valid||hi<lo){continue;}
  if(nodes[node+2u].x>=0){stack[size]=int(nodes[node+2u].x);stack[size+1]=int(nodes[node+2u].y);size+=2;continue;}
  for(auto i=int(lower.w);i<int(lower.w+upper.w);i++){
   auto f=uint(i)*8u;auto a=faces[f].xyz;auto e1=faces[f+1u].xyz;auto e2=faces[f+2u].xyz;
   auto h=cross(direction,e2);auto det=dot(e1,h);if(abs(det)<1e-9){continue;}
   auto inv=1/det;auto s=origin-a;auto u=inv*dot(s,h);if(u<0||u>1){continue;}
   auto q=cross(s,e1);auto v=inv*dot(direction,q);auto t=inv*dot(e2,q);
   if(v<0||u+v>1||t<0.0002||t>=hit.t){continue;}
   hit.t=t;hit.face=i;hit.uv=float2(u,v);if(anyHit){return hit;}
   hit.position=origin+direction*t;hit.normal=unit(faces[f+3u].xyz*(1-u-v)+faces[f+4u].xyz*u+faces[f+5u].xyz*v);
   if(dot(hit.normal,direction)>0){hit.normal=-hit.normal;}
  }
 }return hit;
}
float3 material(Hit h){
 auto surface=uint(h.face)*8u;if(faces[surface].w!=0){return float3(faces[surface+1u].w,faces[surface+2u].w,faces[surface+3u].w);}
 if(params[6].x==0){return float3(145,178,195)/255;}
 auto f=uint(h.face)*8u;auto coord=h.position.xz;
 if(faces[f+7u].z!=0){coord=faces[f+6u].xy*(1-h.uv.x-h.uv.y)+faces[f+6u].zw*h.uv.x+faces[f+7u].xy*h.uv.y;}
 auto xy=uint2(fract(coord)*params[6].yz);auto c=texels[xy.y*uint(params[6].y)+xy.x];
 return float3(float(c&255u),float((c>>8u)&255u),float((c>>16u)&255u))/255;
}
float3 shade(float3 pos,float3 normal,float3 albedo){
 auto color=albedo*params[5].y;
 for(auto l=0u;l<uint(params[7].x);l++){
  auto light=lights[l*2u];auto power=lights[l*2u+1u];auto delta=-light.xyz;auto distance=1000.0;
  if(light.w!=0){delta=light.xyz-pos;distance=length(delta);}
  auto dir=unit(delta);auto axis=float3(1,0,0);if(abs(dir.y)<0.9){axis=float3(0,1,0);}
  auto u=unit(cross(dir,axis));auto v=cross(dir,u);auto visible=0.0;
  for(auto s=0;s<int(params[4].w);s++){
   auto angle=(float(s)+0.5)*2.39996323;auto radius=0.018*sqrt((float(s)+0.5)/params[4].w);
   auto raydir=unit(dir+u*(cos(angle)*radius)+v*(sin(angle)*radius));
   auto blocked=false;if(params[5].w!=0){blocked=intersect(pos+normal*0.0015,raydir,distance-0.003,true).face>=0;}
   if(!blocked){visible+=max(0.0,dot(normal,raydir));}
  }
  auto attenuation=1.0;if(light.w!=0){attenuation=1+0.12*distance*distance;}
  color+=albedo*power.xyz*(power.w*visible/params[4].w/attenuation);
 }return color;
}
float3 trace(float3 origin,float3 direction){
 auto background=params[16].xyz;auto h=intersect(origin,direction,1e30,false);auto t=-1.0;
 if(params[5].z!=0&&direction.y < -1e-7){t=(params[5].x-origin.y)/direction.y;}
 if(t>0&&(h.face<0||t<h.t)){
  auto pos=origin+direction*t;auto c=shade(pos,float3(0,1,0),params[17].xyz);
  if(params[6].w!=0){auto r=intersect(pos+float3(0,0.002,0),float3(direction.x,-direction.y,direction.z),1e30,false);if(r.face>=0){c=c*(1-params[16].w)+shade(r.position,r.normal,material(r))*params[16].w;}}
  auto fog=1-exp(-max(0.0,t-30)*0.025);return c*(1-fog)+background*fog;
 }
 if(h.face>=0){return shade(h.position,h.normal,material(h));}return background;
}
void run(uint3 id){
 auto width=uint(params[4].x);auto height=uint(params[4].y);if(id.x>=width||id.y>=height){return;}
 auto inverse=float4x4(params[0],params[1],params[2],params[3]);auto color=float3(0);
 for(auto s=0;s<int(params[4].z);s++){
  auto pair=params[8u+uint(s)/2u];auto jitter=pair.xy;if(s%2==1){jitter=pair.zw;}
  auto nx=2*(float(id.x)+jitter.x)/float(width)-1;auto ny=1-2*(float(id.y)+jitter.y)/float(height);
  auto a=inverse*float4(nx,ny,-1,1);auto b=inverse*float4(nx,ny,1,1);auto near=a.xyz/a.w;auto far=b.xyz/b.w;
  color+=trace(near,unit(far-near));
 }
 auto rgb=uint3(clamp(color/params[4].z,float3(0),float3(1))*255+0.5);
 pixels[id.y*width+id.x]=rgb.x|(rgb.y<<8u)|(rgb.z<<16u)|0xff000000u;
}

};
kernel void ray_main(device const float4* f [[buffer(0)]], device const float4* n [[buffer(1)]], device const float4* p [[buffer(2)]], device const float4* l [[buffer(3)]], device const uint* t [[buffer(4)]], device uint* o [[buffer(5)]], uint3 id [[thread_position_in_grid]]) { RayKernel k{f,n,p,l,t,o};k.run(id); }

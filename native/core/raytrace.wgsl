// Core image synthesis contract. All geometry/BVH/texture/sample data comes from ray_packet.
@group(0) @binding(0) var<storage,read> faces:array<vec4f>;
@group(0) @binding(1) var<storage,read> nodes:array<vec4f>;
@group(0) @binding(2) var<storage,read> params:array<vec4f>;
@group(0) @binding(3) var<storage,read> lights:array<vec4f>;
@group(0) @binding(4) var<storage,read> texels:array<u32>;
@group(0) @binding(5) var<storage,read_write> pixels:array<u32>;
struct Hit {t:f32, face:i32, uv:vec2f, position:vec3f, normal:vec3f}
fn unit(v:vec3f)->vec3f{return v/max(1e-12,length(v));}
fn intersect(origin:vec3f,direction:vec3f,limit:f32,anyHit:bool)->Hit{
 var hit=Hit(limit,-1,vec2f(0),vec3f(0),vec3f(0));
 if(params[7].z==0){return hit;}
 var stack:array<i32,128>;var size=1;stack[0]=0;
 loop{if(size==0){break;}size-=1;let node=u32(stack[size])*3u;
  let lower=nodes[node];let upper=nodes[node+1u];var lo=0.0;var hi=hit.t;var valid=true;
  for(var k=0;k<3;k++){let d=direction[k];let o=origin[k];if(abs(d)<1e-10){if(o<lower[k]||o>upper[k]){valid=false;}}else{let a=(lower[k]-o)/d;let b=(upper[k]-o)/d;lo=max(lo,min(a,b));hi=min(hi,max(a,b));}}
  if(!valid||hi<lo){continue;}
  if(nodes[node+2u].x>=0){stack[size]=i32(nodes[node+2u].x);stack[size+1]=i32(nodes[node+2u].y);size+=2;continue;}
  for(var i=i32(lower.w);i<i32(lower.w+upper.w);i++){
   let f=u32(i)*8u;let a=faces[f].xyz;let e1=faces[f+1u].xyz;let e2=faces[f+2u].xyz;
   let h=cross(direction,e2);let det=dot(e1,h);if(abs(det)<1e-9){continue;}
   let inv=1/det;let s=origin-a;let u=inv*dot(s,h);if(u<0||u>1){continue;}
   let q=cross(s,e1);let v=inv*dot(direction,q);let t=inv*dot(e2,q);
   if(v<0||u+v>1||t<0.0002||t>=hit.t){continue;}
   hit.t=t;hit.face=i;hit.uv=vec2f(u,v);if(anyHit){return hit;}
   hit.position=origin+direction*t;hit.normal=unit(faces[f+3u].xyz*(1-u-v)+faces[f+4u].xyz*u+faces[f+5u].xyz*v);
   if(dot(hit.normal,direction)>0){hit.normal=-hit.normal;}
  }
 }return hit;
}
fn material(h:Hit)->vec3f{
 let surface=u32(h.face)*8u;if(faces[surface].w!=0){return vec3f(faces[surface+1u].w,faces[surface+2u].w,faces[surface+3u].w);}
 if(params[6].x==0){return vec3f(145,178,195)/255;}
 let f=u32(h.face)*8u;var coord=h.position.xz;
 if(faces[f+7u].z!=0){coord=faces[f+6u].xy*(1-h.uv.x-h.uv.y)+faces[f+6u].zw*h.uv.x+faces[f+7u].xy*h.uv.y;}
 let xy=vec2u(fract(coord)*params[6].yz);let c=texels[xy.y*u32(params[6].y)+xy.x];
 return vec3f(f32(c&255u),f32((c>>8u)&255u),f32((c>>16u)&255u))/255;
}
fn shade(pos:vec3f,normal:vec3f,albedo:vec3f)->vec3f{
 var color=albedo*params[5].y;
 for(var l=0u;l<u32(params[7].x);l++){
  let light=lights[l*2u];let power=lights[l*2u+1u];var delta=-light.xyz;var distance=1000.0;
  if(light.w!=0){delta=light.xyz-pos;distance=length(delta);}
  let dir=unit(delta);var axis=vec3f(1,0,0);if(abs(dir.y)<0.9){axis=vec3f(0,1,0);}
  let u=unit(cross(dir,axis));let v=cross(dir,u);var visible=0.0;
  for(var s=0;s<i32(params[4].w);s++){
   let angle=(f32(s)+0.5)*2.39996323;let radius=0.018*sqrt((f32(s)+0.5)/params[4].w);
   let raydir=unit(dir+u*(cos(angle)*radius)+v*(sin(angle)*radius));
   var blocked=false;if(params[5].w!=0){blocked=intersect(pos+normal*0.0015,raydir,distance-0.003,true).face>=0;}
   if(!blocked){visible+=max(0.0,dot(normal,raydir));}
  }
  var attenuation=1.0;if(light.w!=0){attenuation=1+0.12*distance*distance;}
  color+=albedo*power.xyz*(power.w*visible/params[4].w/attenuation);
 }return color;
}
fn trace(origin:vec3f,direction:vec3f)->vec3f{
 let background=params[16].xyz;let h=intersect(origin,direction,1e30,false);var t=-1.0;
 if(params[5].z!=0&&direction.y < -1e-7){t=(params[5].x-origin.y)/direction.y;}
 if(t>0&&(h.face<0||t<h.t)){
  let pos=origin+direction*t;var c=shade(pos,vec3f(0,1,0),params[17].xyz);
  if(params[6].w!=0){let r=intersect(pos+vec3f(0,0.002,0),vec3f(direction.x,-direction.y,direction.z),1e30,false);if(r.face>=0){c=c*(1-params[16].w)+shade(r.position,r.normal,material(r))*params[16].w;}}
  let fog=1-exp(-max(0.0,t-30)*0.025);return c*(1-fog)+background*fog;
 }
 if(h.face>=0){return shade(h.position,h.normal,material(h));}return background;
}
@compute @workgroup_size(8,8) fn main(@builtin(global_invocation_id) id:vec3u){
 let width=u32(params[4].x);let height=u32(params[4].y);if(id.x>=width||id.y>=height){return;}
 let inverse=mat4x4f(params[0],params[1],params[2],params[3]);var color=vec3f(0);
 for(var s=0;s<i32(params[4].z);s++){
  let pair=params[8u+u32(s)/2u];var jitter=pair.xy;if(s%2==1){jitter=pair.zw;}
  let nx=2*(f32(id.x)+jitter.x)/f32(width)-1;let ny=1-2*(f32(id.y)+jitter.y)/f32(height);
  let a=inverse*vec4f(nx,ny,-1,1);let b=inverse*vec4f(nx,ny,1,1);let near=a.xyz/a.w;let far=b.xyz/b.w;
  color+=trace(near,unit(far-near));
 }
 let rgb=vec3u(clamp(color/params[4].z,vec3f(0),vec3f(1))*255+0.5);
 pixels[id.y*width+id.x]=rgb.x|(rgb.y<<8u)|(rgb.z<<16u)|0xff000000u;
}

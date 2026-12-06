#include "editor.hpp"
#include "imgui_internal.h"
#include "../core/graphics.hpp"
#include "../core/rendering.hpp"
#include "../core/raytrace.hpp"
#include <chrono>
namespace studio {
SceneDrawing Editor::paint_scene(ImDrawList *list,const ViewCamera &camera,bool telemetry){
  auto &d=engine.document;
  auto drawing=scene_drawing(camera,asset.positions,asset.posed_normals,asset.indices);
  auto &projected=drawing.vertices;
  auto &triangles=drawing.triangles;
  auto previous_flags = list->Flags;
  list->Flags &= ~ImDrawListFlags_AntiAliasedFill;
  auto render_start=std::chrono::steady_clock::now();
  ShadowScene shadows(asset.positions,asset.indices);
  Lighting lighting(d.rendering,d.lights);
  bool textured=d.rendering["mode"]=="Textured",wire=d.rendering["mode"]=="Wireframe";
  auto pack_color=[](Vector3 c,float base=255.f){return IM_COL32(int(c[0]*base),int(c[1]*base),int(c[2]*base),255);};
  if(d.rendering["ground"].get<bool>()){
    float floor=1e9f;for(size_t i=1;i<asset.rest.size();i+=3)floor=std::min(floor,asset.rest[i]);floor-=.025f;
    constexpr int grid=48;float extent=std::max(asset.radius*1.5f,2.f),step=extent*2/grid;
    if(telemetry)shadow_mask=Json::array();
    for(int z=0;z<grid;z++)for(int x=0;x<grid;x++){
      float px=asset.center[0]-extent+x*step,pz=asset.center[2]-extent+z*step;
      auto shade=lighting.color({px+step*.5f,floor,pz+step*.5f},{0,1,0},&shadows);
      auto a=camera.project({px,floor,pz}),b=camera.project({px+step,floor,pz}),c=camera.project({px+step,floor,pz+step}),e=camera.project({px,floor,pz+step});
      auto col=pack_color(shade,110);list->AddQuadFilled({a[0],a[1]},{b[0],b[1]},{c[0],c[1]},{e[0],e[1]},col);
      if(telemetry)shadow_mask.push_back(lighting.bits({px+step*.5f,floor,pz+step*.5f},{0,1,0},shadows));
    }
  }
  if(textured)list->PushTexture(texture_ref());
  for (auto t : triangles) {
    auto a=projected[t.a],b=projected[t.b],c=projected[t.c];
    auto shade=lighting.surface(asset.positions,asset.posed_normals,{t.a,t.b,t.c},shadows);auto color=pack_color(shade);
    if(wire){list->AddTriangle({a[0],a[1]},{b[0],b[1]},{c[0],c[1]},IM_COL32(145,178,195,255));continue;}
    if(textured){
      list->PrimReserve(3,3);
      for(auto id:{t.a,t.b,t.c}){auto q=projected[id];auto uv=asset.uv[id];list->PrimVtx({q[0],q[1]},{uv[0],uv[1]},color);}
    }else {auto base=asset.colors[t.a];list->AddTriangleFilled({a[0],a[1]},{b[0],b[1]},{c[0],c[1]},IM_COL32(int(255*base[0]*shade[0]),int(255*base[1]*shade[1]),int(255*base[2]*shade[2]),255));}
  }
  if(textured)list->PopTexture();
  if(telemetry)render_ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-render_start).count();
  list->Flags=previous_flags;
  return drawing;
}
void Editor::render_scene(ImDrawList &list,ImDrawData &data,int width,int height){
  if(width<16||height<16||width>4096||height>4096)throw std::runtime_error("Invalid output size");
  list._ResetForNewFrame();
  list.PushTexture(ImGui::GetIO().Fonts->TexRef);
  list.PushClipRect({0,0},{float(width),float(height)},false);
  list.AddRectFilled({0,0},{float(width),float(height)},IM_COL32(24,30,38,255));
  ViewCamera camera(engine.document.camera,asset.center,0,0,float(width),float(height));
  if(engine.document.render_camera>=0)camera=ViewCamera(camera_pose(engine.document.cameras.at(engine.document.render_camera),engine.document.frame),0,0,float(width),float(height));
  if(engine.document.rendering.value("engine",std::string("Preview"))=="RayTracing"){
    float floor=1e9f;for(size_t i=1;i<asset.rest.size();i+=3)floor=std::min(floor,asset.rest[i]);floor-=.025f;
    RayOptions options{width,height,4,4,true};
    auto settings=engine.document.rendering;
    if(!asset.import_ranges.empty()){auto ranges=settings.value("surfaceRanges",Json::array());for(auto &r:asset.import_ranges)ranges.push_back(r);settings["surfaceRanges"]=ranges;}
    RayImage image;
    if(engine.document.rendering.value("rayBackend",std::string("CPU"))=="GPU"){
      if(!gpu_raytrace)throw std::runtime_error("GPU ray tracing unavailable; select CPU explicitly");
      image=gpu_raytrace(ray_packet(camera,asset.positions,asset.posed_normals,asset.indices,settings,engine.document.lights,floor,options,asset.uv),options);
    }else image=raytrace(camera,asset.positions,asset.posed_normals,asset.indices,settings,engine.document.lights,floor,options,asset.uv);ray_ms=image.milliseconds;
    if(!ray_texture||ray_texture->Width!=width||ray_texture->Height!=height){
      if(ray_texture){ray_texture->WantDestroyNextFrame=true;material_textures.push_back(std::move(ray_texture));}
      ray_texture=std::make_unique<ImTextureData>();ray_texture->Create(ImTextureFormat_RGBA32,width,height);ray_texture->UseColors=true;ImGui::RegisterUserTexture(ray_texture.get());ImGui::GetPlatformIO().Textures.push_back(ray_texture.get());
    }
    std::copy(image.rgba.begin(),image.rgba.end(),ray_texture->Pixels);
    if(ray_texture->Status==ImTextureStatus_OK){ray_texture->Updates.resize(0);ray_texture->UpdateRect={0,0,(unsigned short)width,(unsigned short)height};ray_texture->Updates.push_back(ray_texture->UpdateRect);ray_texture->SetStatus(ImTextureStatus_WantUpdates);}
    list.AddImage(ray_texture->GetTexRef(),{0,0},{float(width),float(height)});
  }else paint_scene(&list,camera,false);
  list.PopClipRect();list.PopTexture();
  data.Clear();data.Valid=true;data.DisplayPos={0,0};data.DisplaySize={float(width),float(height)};data.FramebufferScale={1,1};
  data.OwnerViewport=ImGui::GetMainViewport();data.Textures=&ImGui::GetPlatformIO().Textures;data.AddDrawList(&list);
}
Json Editor::framing() const {
  auto &d=engine.document;
  if(d.render_camera<0 && d.model!="lamp-stage-rigged")return Json::object();
  ViewCamera c(d.camera,asset.center,0,0,1280,720);
  if(d.render_camera>=0)c=ViewCamera(camera_pose(d.cameras.at(d.render_camera),d.frame),0,0,1280,720);
  std::array<float,4> box{1280,720,0,0};float depth=1e9f;int count=0;
  for(size_t v=0;v<asset.owners.size();v++){
    int j=asset.owners[v][0];bool lamp=d.model!="lamp-stage-rigged";
    while(j>=0){if(d.joints[j].name=="LampRoot_JNT")lamp=true;j=d.joints[j].parent;}
    if(!lamp)continue;auto p=c.project({asset.positions[v*3],asset.positions[v*3+1],asset.positions[v*3+2]});
    box[0]=std::min(box[0],p[0]);box[1]=std::min(box[1],p[1]);box[2]=std::max(box[2],p[0]);box[3]=std::max(box[3],p[1]);depth=std::min(depth,p[2]);count++;
  }
  float margin=std::min({box[0],box[1],1280-box[2],720-box[3]});
  Json result={{"matrix",c.matrix},{"lampBounds",box},{"marginPixels",margin},{"minimumDepth",depth},{"vertices",count},{"resolution",{1280,720}}};
  if(d.render_camera>=0)result["cameraPose"]=camera_pose(d.cameras.at(d.render_camera),d.frame);
  return result;
}

}

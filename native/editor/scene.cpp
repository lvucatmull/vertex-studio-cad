#include "editor.hpp"
#include "imgui_internal.h"
#include "../core/graphics.hpp"
#include "../core/rendering.hpp"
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
    }else list->AddTriangleFilled({a[0],a[1]},{b[0],b[1]},{c[0],c[1]},IM_COL32(int(145*shade[0]),int(178*shade[1]),int(195*shade[2]),255));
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
  paint_scene(&list,camera,false);
  list.PopClipRect();list.PopTexture();
  data.Clear();data.Valid=true;data.DisplayPos={0,0};data.DisplaySize={float(width),float(height)};data.FramebufferScale={1,1};
  data.OwnerViewport=ImGui::GetMainViewport();data.Textures=&ImGui::GetPlatformIO().Textures;data.AddDrawList(&list);
}
}

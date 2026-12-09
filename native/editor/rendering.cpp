#include "editor.hpp"
#include "imgui_internal.h"
#include "../core/rendering.hpp"
namespace studio {
ImTextureRef Editor::texture_ref(){
  auto source=engine.document.rendering;
  source.erase("mode");source.erase("ambient");source.erase("shadows");source.erase("ground");
  if(!material_texture||source!=texture_source){
    auto pixels=texture_pixels(engine.document.rendering);
    if(material_texture)material_texture->WantDestroyNextFrame=true;
    auto next=std::make_unique<ImTextureData>();next->Create(ImTextureFormat_RGBA32,pixels.width,pixels.height);
    std::copy(pixels.rgba.begin(),pixels.rgba.end(),next->Pixels);next->UseColors=true;
    ImGui::RegisterUserTexture(next.get());material_texture=next.get();material_textures.push_back(std::move(next));texture_source=source;
  }
  return material_texture->GetTexRef();
}
void Editor::rendering_panels(){
  auto &d=engine.document;
  if(render_open&&feature_here(Render)){
    ImGui::SetNextWindowSize({350,260},ImGuiCond_FirstUseEver);
    if(begin_feature(Render)){
      for(auto method:{"Preview","RayTracing"}){if(ImGui::RadioButton(method,d.rendering.value("engine",std::string("Preview"))==method))command({{"op","renderSettings"},{"settings",{{"engine",method}}}});remember((std::string("Render engine ")+method).c_str());}
      for(auto backend:{"CPU","GPU"}){auto label=std::string("Ray backend ")+backend;if(ImGui::RadioButton(label.c_str(),d.rendering.value("rayBackend",std::string("CPU"))==backend))command({{"op","renderSettings"},{"settings",{{"rayBackend",backend}}}});remember(label.c_str());}
      ImGui::TextWrapped("GPU: %s. Failures stop export; select CPU to retry.",gpu_backend.c_str());
      for(int height:{720,1080}){auto label=std::to_string(height)+"p output";if(ImGui::RadioButton(label.c_str(),d.rendering.value("outputHeight",720)==height))command({{"op","renderSettings"},{"settings",{{"outputHeight",height}}}});remember(label.c_str());}
      for(auto mode:{"Solid","Textured","Wireframe"}){if(ImGui::RadioButton(mode,d.rendering["mode"]==mode))command({{"op","renderSettings"},{"settings",{{"mode",mode}}}});remember((std::string("Render ")+mode).c_str());}
      float ambient=d.rendering["ambient"];if(ImGui::SliderFloat("Ambient",&ambient,0,1))command({{"op","renderSettings"},{"settings",{{"ambient",ambient}}}});
      bool shadows=d.rendering["shadows"];if(ImGui::Checkbox("Cast shadows",&shadows))command({{"op","renderSettings"},{"settings",{{"shadows",shadows}}}});remember("Cast shadows");
      bool ground=d.rendering["ground"];if(ImGui::Checkbox("Ground receiver",&ground))command({{"op","renderSettings"},{"settings",{{"ground",ground}}}});
      ImGui::TextWrapped("Editor: fast preview. Export RayTracing: shared BVH closest surface, smooth normals, 4 pixel samples, 4 area-light shadow rays and one ground reflection bounce. Infinite ground receiver. GPU compute traversal; no dedicated RT hardware claim or global illumination.");
    }ImGui::End();
  }
  if(textures_open&&feature_here(Textures)){
    ImGui::SetNextWindowSize({350,350},ImGuiCond_FirstUseEver);
    if(begin_feature(Textures)){
      for(auto name:{"checker","fabric"}){if(ImGui::Button(name))command({{"op","renderSettings"},{"settings",{{"texture",name},{"mode","Textured"}}}});remember((std::string("Texture ")+name).c_str());ImGui::SameLine();}ImGui::NewLine();
      ImGui::BeginDisabled(!import_texture||!edit_available());if(ImGui::Button("Import PNG..."))import_texture();remember("Import PNG");ImGui::EndDisabled();
      ImGui::Image(texture_ref(),{160,160});
      ImGui::TextWrapped("Original checker and fabric assets. PNG imports are embedded as RGBA in the project, maximum 512 x 512. Imported UVs or fixed rest-space planar mapping follow skinning and vertex edits.");
    }ImGui::End();
  }
  if(lights_open&&feature_here(Lights)){
    ImGui::SetNextWindowSize({390,440},ImGuiCond_FirstUseEver);
    if(begin_feature(Lights)){
      auto lights=d.lights;
      ImGui::BeginDisabled(!edit_available()||lights.size()>=8);
      for(auto type:{"directional","point"}){
        if(ImGui::Button((std::string("Add ")+type).c_str())){auto light=default_lights()[0];light["type"]=type;if(std::string(type)=="point")light["vector"]={2,3,2};lights.push_back(light);command({{"op","lights"},{"lights",lights}});light_selected=int(lights.size())-1;}
        remember((std::string("Add ")+type).c_str());ImGui::SameLine();
      }ImGui::NewLine();ImGui::EndDisabled();
      for(int i=0;i<int(d.lights.size());i++){auto label=std::to_string(i+1)+" "+d.lights[i]["type"].get<std::string>();if(ImGui::Selectable(label.c_str(),light_selected==i))light_selected=i;remember((std::string("Light ")+std::to_string(i)).c_str());}
      light_selected=std::clamp(light_selected,0,std::max(0,int(d.lights.size())-1));
      if(!d.lights.empty()){
        lights=d.lights;auto &light=lights[light_selected];
        bool enabled=light["enabled"];if(ImGui::Checkbox("Enabled",&enabled)){light["enabled"]=enabled;command({{"op","lights"},{"lights",lights}});}remember("Light enabled");
        auto edit=[&](const char *label,auto widget,auto update){
          bool changed=widget();remember(label);
          if(ImGui::IsItemActivated()){command({{"op","beginEdit"}});playing=false;}
          if(changed&&engine.drag_base){auto next=engine.drag_base->lights;update(next[light_selected]);command({{"op","previewEdit"},{"command",{{"op","lights"},{"lights",next}}}});}
          if(engine.drag_base&&(ImGui::IsKeyPressed(ImGuiKey_Escape)||ImGui::GetIO().AppFocusLost))command({{"op","cancelDrag"}});
          else if(engine.drag_base&&ImGui::IsItemDeactivated())command({{"op","endDrag"}});
        };
        auto color=light["color"].get<Vector3>();edit("Light color",[&]{return ImGui::ColorEdit3("Color",color.data());},[&](Json &l){l["color"]=color;});
        float intensity=light["intensity"];edit("Light intensity",[&]{return ImGui::DragFloat("Intensity",&intensity,.02f,0,10);},[&](Json &l){l["intensity"]=intensity;});
        auto v=light["vector"].get<Vector3>();bool point=light["type"]=="point";
        for(int a=0;a<3;a++){
          std::string label=std::string(point?"Position ":"Direction ")+char('X'+a);
          edit((std::string("Light ")+label).c_str(),[&]{return ImGui::DragFloat(label.c_str(),&v[a],.03f,-100,100,"%.3f");},[&](Json &l){l["vector"]=v;});
        }
        ImGui::BeginDisabled(!edit_available());if(ImGui::Button("Remove light")){lights=d.lights;lights.erase(lights.begin()+light_selected);command({{"op","lights"},{"lights",lights}});}remember("Remove light");ImGui::EndDisabled();
      }
      ImGui::TextWrapped("Drag position or direction: every frame rebuilds visibility from the evaluated mesh. One Undo per drag. Up to eight lights.");
    }ImGui::End();
  }
}
}

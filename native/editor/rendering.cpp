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
  if(render_open){
    ImGui::SetNextWindowSize({350,260},ImGuiCond_FirstUseEver);
    if(ImGui::Begin("Render Settings",&render_open)){
      for(auto mode:{"Solid","Textured","Wireframe"}){if(ImGui::RadioButton(mode,d.rendering["mode"]==mode))command({{"op","renderSettings"},{"settings",{{"mode",mode}}}});remember((std::string("Render ")+mode).c_str());}
      float ambient=d.rendering["ambient"];if(ImGui::SliderFloat("Ambient",&ambient,0,1))command({{"op","renderSettings"},{"settings",{{"ambient",ambient}}}});
      bool ground=d.rendering["ground"];if(ImGui::Checkbox("Ground receiver",&ground))command({{"op","renderSettings"},{"settings",{{"ground",ground}}}});
      ImGui::TextWrapped("Direct Lambert lighting, hard ray shadows. Ground uses a 48 x 48 grid; surfaces use triangle-center visibility. No reflections or PBR.");
    }ImGui::End();
  }
  if(textures_open){
    ImGui::SetNextWindowSize({350,350},ImGuiCond_FirstUseEver);
    if(ImGui::Begin("Texture Assets",&textures_open)){
      for(auto name:{"checker","fabric"}){if(ImGui::Button(name))command({{"op","renderSettings"},{"settings",{{"texture",name},{"mode","Textured"}}}});remember((std::string("Texture ")+name).c_str());ImGui::SameLine();}ImGui::NewLine();
      ImGui::BeginDisabled(!import_texture||!edit_available());if(ImGui::Button("Import PNG..."))import_texture();remember("Import PNG");ImGui::EndDisabled();
      ImGui::Image(texture_ref(),{160,160});
      ImGui::TextWrapped("Original checker and fabric assets. PNG imports are embedded as RGBA in the project, maximum 512 x 512. Imported UVs or fixed rest-space planar mapping follow skinning and vertex edits.");
    }ImGui::End();
  }
}
}

#include "editor.hpp"
#include <algorithm>
#include <cmath>
#include <map>
namespace studio {
const char *Editor::feature_name(int id) const {
  static const char *names[]={"Modeling Toolkit","Character / Animation Layers","Render Settings","Texture Assets","Lights","Camera Attributes","Shot Review","Import Options","Settings"};
  return names[id];
}
bool &Editor::feature_open(int id) {
  bool *flags[]={&modeling_open,&controls_open,&render_open,&textures_open,&lights_open,&camera_open,&review_open,&import_options_open,&preferences_open};
  return *flags[id];
}
void Editor::open_feature(int id){if(!edit_available()){status="Finish the current edit before changing panels";return;}feature_open(id)=true;active_feature=id;focus_feature=id;}
bool Editor::feature_here(int id) const {
  if(panel_surface>=0)return panel_surface==id;
  if(placements[id].detached)return !native_chrome;
  return active_feature==id;
}
bool Editor::begin_feature(int id){
  auto &p=placements[id];auto size=ImGui::GetIO().DisplaySize;bool was_detached=p.detached;
  ImGuiWindowFlags flags=ImGuiWindowFlags_NoCollapse;
  if(panel_surface>=0){ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(size);flags=ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoTitleBar;}
  else if(!p.detached){float top=(native_chrome?46:108)*std::max(1.f,ui_scale*font_scale),width=std::min(dock_width,size.x*.48f);ImGui::SetNextWindowPos({size.x-width,top});ImGui::SetNextWindowSize({width,std::max(160.f,size.y-top)});flags=ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse;}
  else {float width=std::min(p.w,std::max(300.f,size.x-20)),height=std::min(p.h,std::max(240.f,size.y-20));auto condition=reposition_features[id]?ImGuiCond_Always:ImGuiCond_Appearing;ImGui::SetNextWindowPos({std::clamp(p.x,0.f,std::max(0.f,size.x-width)),std::clamp(p.y,26.f,std::max(26.f,size.y-height))},condition);ImGui::SetNextWindowSize({width,height},condition);reposition_features[id]=false;}
  if(focus_feature==id&&panel_surface<0){ImGui::SetNextWindowFocus();focus_feature=-1;}
  bool visible=ImGui::Begin(feature_name(id),edit_available()?&feature_open(id):nullptr,flags);
  if(!visible)return false;
  ImGui::BeginDisabled(!edit_available());
  if(ImGui::SmallButton(p.detached?"Dock Right":"Detach")){if(edit_available()){p.detached=!p.detached;active_feature=id;reposition_features[id]=true;}else status="Finish the current edit before moving a panel";}remember((std::string(feature_name(id))+" placement").c_str());
  ImGui::SameLine();if(ImGui::SmallButton("Close"))feature_open(id)=false;remember((std::string(feature_name(id))+" close").c_str());
  if(!p.detached){
    if(ImGui::BeginCombo("##Docked panels",feature_name(id))){for(int n=0;n<feature_count;n++)if(feature_open(n)&&!placements[n].detached){if(ImGui::Selectable(feature_name(n),n==id))active_feature=n;}ImGui::EndCombo();}remember("Docked panels");
  }else if(!native_chrome){if(was_detached){auto pos=ImGui::GetWindowPos(),s=ImGui::GetWindowSize();p.x=pos.x;p.y=pos.y;p.w=s.x;p.h=s.y;}ImGui::TextWrapped("Browser: movable in-page window. OS windows are available in the macOS app.");}
  ImGui::EndDisabled();ImGui::Separator();return true;
}
Json Editor::workspace_preferences() const {
  Json panels=Json::array();auto *self=const_cast<Editor*>(this);
  for(int i=0;i<feature_count;i++){auto &p=placements[i];panels.push_back({{"open",self->feature_open(i)},{"detached",p.detached},{"rect",{p.x,p.y,p.w,p.h}}});}
  return {{"version",1},{"theme",appearance},{"accent",accent},{"uiScale",ui_scale},{"fontScale",font_scale},{"dockWidth",dock_width},{"activePanel",active_feature},{"panels",panels},{"visibility",panel_visible}};
}
static float bounded(const Json &j,const char *key,float fallback,float low,float high){if(!j.contains(key))return fallback;float value=j.at(key).get<float>();if(!std::isfinite(value))throw std::runtime_error("Setting must be finite");return std::clamp(value,low,high);}
void Editor::load_preferences(const Json &j){
  if(!j.is_object()||j.value("version",1)!=1)throw std::runtime_error("Unsupported preferences version");
  // Parse into a copy first; malformed storage must never partially replace live settings.
  int theme=std::clamp(j.value("theme",appearance),0,2),color=std::clamp(j.value("accent",accent),0,3),active=std::clamp(j.value("activePanel",active_feature),-1,feature_count-1);
  float scale=bounded(j,"uiScale",ui_scale,.8f,1.35f),font=bounded(j,"fontScale",font_scale,.8f,1.5f),width=bounded(j,"dockWidth",dock_width,320,620);
  auto next=placements;std::array<bool,feature_count> opened{};for(int i=0;i<feature_count;i++)opened[i]=feature_open(i);
  auto visibility=panel_visible;
  if(j.contains("visibility"))visibility=j.at("visibility").get<decltype(visibility)>();
  if(j.contains("panels")){auto panels=j.at("panels");if(!panels.is_array()||panels.size()!=feature_count)throw std::runtime_error("Invalid panel layout");for(int i=0;i<feature_count;i++){auto &p=next[i];opened[i]=panels[i].at("open").get<bool>();p.detached=panels[i].at("detached").get<bool>();auto r=panels[i].at("rect").get<std::array<float,4>>();for(float v:r)if(!std::isfinite(v))throw std::runtime_error("Invalid panel rectangle");p.x=std::clamp(r[0],-10000.f,10000.f);p.y=std::clamp(r[1],-10000.f,10000.f);p.w=std::clamp(r[2],320.f,1600.f);p.h=std::clamp(r[3],240.f,1600.f);}}
  appearance=theme;accent=color;ui_scale=scale;font_scale=font;dock_width=width;active_feature=active;placements=next;panel_visible=visibility;
  for(int i=0;i<feature_count;i++)feature_open(i)=previous_open[i]=opened[i];
  reposition_features.fill(true);focus_feature=active_feature;
}
void Editor::reset_workspace(){placements={};for(int i=0;i<feature_count;i++)feature_open(i)=false;panel_visible={true,true,true,false,true};if(native_chrome)panel_visible[0]=false;active_feature=-1;dock_width=420;}
void Editor::persist_preferences(){auto text=workspace_preferences().dump();if(text==saved_preferences)return;if(save_preferences){try{save_preferences(text);saved_preferences=text;}catch(const std::exception&e){status=std::string("Preferences could not be saved: ")+e.what();}}}
void Editor::apply_preferences(){
  bool dark=appearance==0||(appearance==2&&(platform_dark?platform_dark():system_dark));
  static std::map<ImGuiContext*,ImGuiStyle> originals;
  auto context=ImGui::GetCurrentContext();if(!originals.count(context))originals[context]=ImGui::GetStyle();
  if(dark)ImGui::GetStyle()=originals.at(context);else ImGui::StyleColorsLight();
  auto &s=ImGui::GetStyle();s.WindowPadding={12*ui_scale,12*ui_scale};s.FramePadding={8*ui_scale,5*ui_scale};s.ItemSpacing={8*ui_scale,6*ui_scale};s.FrameRounding=3*ui_scale;s.FontScaleMain=ui_scale*font_scale;
  ImVec4 colors[]={{.85f,.68f,.36f,1},{.22f,.56f,.88f,1},{.23f,.68f,.48f,1},{.67f,.4f,.83f,1}};auto c=colors[accent];
  for(auto i:{ImGuiCol_CheckMark,ImGuiCol_SliderGrab,ImGuiCol_SliderGrabActive,ImGuiCol_TabSelectedOverline})s.Colors[i]=c;
  c.w=.55f;for(auto i:{ImGuiCol_Header,ImGuiCol_HeaderActive,ImGuiCol_ButtonActive})s.Colors[i]=c;
}
void Editor::preferences_panel(){
  if(!preferences_open||!feature_here(Preferences))return;
  if(begin_feature(Preferences)){
    ImGui::TextUnformatted("Appearance");
    ImGui::Combo("Theme",&appearance,"Dark\0Light\0System\0");remember("Settings theme");
    ImGui::SliderFloat("UI size",&ui_scale,.8f,1.35f,"%.2fx");remember("Settings UI size");
    ImGui::SliderFloat("Font scale",&font_scale,.8f,1.5f,"%.2fx");remember("Settings font scale");
    ImGui::Combo("Accent",&accent,"Gold\0Blue\0Green\0Purple\0");remember("Settings accent");
    ImGui::SliderFloat("Right panel width",&dock_width,320,620,"%.0f px");remember("Settings dock width");
    ImGui::Separator();ImGui::TextWrapped("Applies immediately to all editor windows. Stored on this device, separately from shot files.");
    ImGui::BeginDisabled(!edit_available());
    if(ImGui::Button("Reset panel layout")){reset_workspace();open_feature(Preferences);}remember("Reset panel layout");
    if(ImGui::Button("Restore defaults")){appearance=0;accent=0;ui_scale=font_scale=1;reset_workspace();open_feature(Preferences);}remember("Restore defaults");
    ImGui::EndDisabled();
  }ImGui::End();
}
bool Editor::preferences_command(const Json &c){
  auto op=c.at("op").get<std::string>();
  if(op=="preferences"){load_preferences(c.at("data"));persist_preferences();return true;}
  if(op=="panel"){int id=c.at("id");if(id<0||id>=feature_count)throw std::runtime_error("Invalid panel");if(!edit_available())throw std::runtime_error("Finish the current edit before moving a panel");auto action=c.at("action").get<std::string>();if(action=="open")open_feature(id);else if(action=="close")feature_open(id)=false;else if(action=="detach"||action=="dock"){open_feature(id);placements[id].detached=action=="detach";}else throw std::runtime_error("Invalid panel action");persist_preferences();return true;}
  if(op=="resetPreferences"){appearance=accent=0;ui_scale=font_scale=1;reset_workspace();persist_preferences();return true;}
  return false;
}
void Editor::draw_surface(int id){panel_surface=id;auto main_widgets=widgets;widgets=Json::object();apply_preferences();ImGui::BeginDisabled(input_locked);draw_features();ImGui::EndDisabled();surface_widgets[id]=widgets;widgets=std::move(main_widgets);panel_surface=-1;persist_preferences();}
} // namespace studio

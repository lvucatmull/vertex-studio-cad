#include "theme.hpp"
#include <algorithm>
namespace studio::ui {
bool tool_button(const char *label, int icon, bool selected) {
  bool hit = ImGui::Button((std::string("##tool-")+label).c_str(), {std::max(48.f,ImGui::GetContentRegionAvail().x), ImGui::GetFrameHeight()+4});
  auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  auto *draw = ImGui::GetWindowDrawList();
  ImU32 color = ImGui::GetColorU32(selected?ImGuiCol_CheckMark:ImGuiCol_Text);
  draw->AddRectFilled(a, b,
                      ImGui::GetColorU32(selected?ImGuiCol_Header:ImGui::IsItemHovered()?ImGuiCol_ButtonHovered:ImGuiCol_Button),
                      3);
  draw->AddRect(a, b, ImGui::GetColorU32(ImGuiCol_Border), 3);
  if(ImGui::IsItemFocused())draw->AddRect(a,b,ImGui::GetColorU32(ImGuiCol_NavCursor),3.f,2.f);
  ImVec2 p{a.x + 14, a.y + 14};
  if (icon == 0) {
    draw->AddLine({p.x - 7, p.y}, {p.x + 7, p.y}, color, 1.5f);
    draw->AddLine({p.x, p.y - 7}, {p.x, p.y + 7}, color, 1.5f);
    draw->AddTriangleFilled({p.x + 8, p.y}, {p.x + 3, p.y - 3}, {p.x + 3, p.y + 3}, color);
    draw->AddTriangleFilled({p.x, p.y - 8}, {p.x - 3, p.y - 3}, {p.x + 3, p.y - 3}, color);
  } else if (icon == 1) {
    draw->AddCircle(p, 6, color, 16, 1.5f);
    draw->AddTriangleFilled({p.x + 7, p.y - 6}, {p.x + 7, p.y + 1}, {p.x + 1, p.y - 4}, color);
  } else {
    draw->AddRect({p.x - 6, p.y - 6}, {p.x + 6, p.y + 6}, color);
    draw->AddLine({p.x - 3, p.y + 3}, {p.x + 8, p.y - 8}, color, 1.5f);
    draw->AddTriangleFilled({p.x + 8, p.y - 8}, {p.x + 2, p.y - 8}, {p.x + 8, p.y - 2}, color);
  }
  if(b.x-a.x>ImGui::CalcTextSize(label).x+34)draw->AddText({a.x + 28, a.y + 7}, color, label);
  return hit;
}
static ImVec4 color(unsigned hex, float alpha = 1) {
  return {float((hex >> 16) & 255) / 255, float((hex >> 8) & 255) / 255, float(hex & 255) / 255,
          alpha};
}
void appearance(bool dark,int accent,float scale,float font){
  // Shared semantic tokens for all main, docked and independent editor surfaces.
  auto &s=ImGui::GetStyle();s=ImGuiStyle();
  if(dark)ImGui::StyleColorsDark(&s);else ImGui::StyleColorsLight(&s);
  auto *c=s.Colors;
  c[ImGuiCol_Text]=color(dark?0xe8e9ec:0x25262a);
  c[ImGuiCol_TextDisabled]=color(dark?0xa6a8b0:0x666973);
  c[ImGuiCol_WindowBg]=color(dark?0x25262a:0xf4f4f6);
  c[ImGuiCol_ChildBg]=color(dark?0x202125:0xeaeaec);
  c[ImGuiCol_PopupBg]=color(dark?0x2b2c31:0xffffff);
  c[ImGuiCol_Border]=color(dark?0x404147:0xc6c7cd);
  c[ImGuiCol_FrameBg]=color(dark?0x1e1f23:0xffffff);
  c[ImGuiCol_FrameBgHovered]=color(dark?0x35363d:0xe5e6eb);
  c[ImGuiCol_FrameBgActive]=color(dark?0x3e4048:0xd9dce4);
  c[ImGuiCol_Button]=color(dark?0x303137:0xe4e5e9);
  c[ImGuiCol_ButtonHovered]=color(dark?0x41434c:0xd3d5dc);
  c[ImGuiCol_Tab]=c[ImGuiCol_ChildBg];c[ImGuiCol_TabDimmed]=c[ImGuiCol_ChildBg];
  c[ImGuiCol_TitleBg]=c[ImGuiCol_ChildBg];c[ImGuiCol_TitleBgActive]=c[ImGuiCol_ChildBg];
  c[ImGuiCol_MenuBarBg]=c[ImGuiCol_ChildBg];c[ImGuiCol_Separator]=c[ImGuiCol_Border];
  unsigned dark_accents[]={0xd6b77b,0x8db9ee,0x83c6a6,0xc0a0e4};
  unsigned light_accents[]={0x795b20,0x245f9b,0x216c4b,0x71449a};
  auto a=color(dark?dark_accents[accent]:light_accents[accent]);
  for(auto id:{ImGuiCol_CheckMark,ImGuiCol_SliderGrab,ImGuiCol_SliderGrabActive,ImGuiCol_NavCursor,ImGuiCol_TabSelectedOverline,ImGuiCol_TabDimmedSelectedOverline,ImGuiCol_SeparatorActive})c[id]=a;
  a.w=dark?.24f:.16f;for(auto id:{ImGuiCol_Header,ImGuiCol_ButtonActive,ImGuiCol_TabSelected,ImGuiCol_TabDimmedSelected,ImGuiCol_TextSelectedBg})c[id]=a;
  a.w=dark?.34f:.23f;for(auto id:{ImGuiCol_HeaderHovered,ImGuiCol_HeaderActive,ImGuiCol_TabHovered})c[id]=a;
  s.WindowPadding={12,12};s.FramePadding={8,5};s.ItemSpacing={8,7};s.ItemInnerSpacing={7,5};
  s.WindowRounding=0;s.FrameRounding=s.PopupRounding=s.GrabRounding=4;
  s.FrameBorderSize=s.WindowBorderSize=1;s.ScrollbarSize=12;s.GrabMinSize=16;s.DisabledAlpha=.55f;
  s.ScaleAllSizes(scale);s.FontSizeBase=13;s.FontScaleMain=scale*font;
}
void apply_theme(const std::string &font_path) {
  auto &io = ImGui::GetIO();
  ImFontConfig config;
  config.SizePixels = 13;
  io.Fonts->AddFontFromFileTTF(font_path.c_str(), 13, &config);
  auto &s = ImGui::GetStyle();
  s.FontSizeBase = 13;
  s.WindowPadding = {12, 12};
  s.FramePadding = {8, 5};
  s.ItemSpacing = {8, 6};
  s.ItemInnerSpacing = {7, 4};
  s.WindowRounding = 0;
  s.FrameRounding = 3;
  s.GrabRounding = 3;
  s.PopupRounding = 3;
  s.WindowBorderSize = 1;
  s.FrameBorderSize = 1;
  s.ScrollbarSize = 10;
  s.GrabMinSize = 16;
  s.DisabledAlpha = .5f;
  auto *c = s.Colors;
  c[ImGuiCol_Text] = color(0xe0e5ed);
  c[ImGuiCol_TextDisabled] = color(0x9ba8b9);
  c[ImGuiCol_WindowBg] = color(0x222831);
  c[ImGuiCol_ChildBg] = color(0x20252c);
  c[ImGuiCol_PopupBg] = color(0x252c36);
  c[ImGuiCol_Border] = color(0x373e48);
  c[ImGuiCol_BorderShadow] = color(0x12161b, 0);
  c[ImGuiCol_FrameBg] = color(0x1c2026);
  c[ImGuiCol_FrameBgHovered] = color(0x323841);
  c[ImGuiCol_FrameBgActive] = color(0x3c4148);
  c[ImGuiCol_Button] = color(0x2a3039);
  c[ImGuiCol_ButtonHovered] = color(0x353b45);
  c[ImGuiCol_ButtonActive] = color(0x494437);
  c[ImGuiCol_Header] = color(0x494437);
  c[ImGuiCol_HeaderHovered] = color(0x353b45);
  c[ImGuiCol_HeaderActive] = color(0x5b5039);
  c[ImGuiCol_Tab] = color(0x2a3039);
  c[ImGuiCol_TabHovered] = color(0x494437);
  c[ImGuiCol_TabSelected] = color(0x5b5039);
  c[ImGuiCol_TabSelectedOverline] = color(0xd9bc83);
  c[ImGuiCol_CheckMark] = color(0xd9bc83);
  c[ImGuiCol_SliderGrab] = color(0xd9bc83);
  c[ImGuiCol_SliderGrabActive] = color(0xeed4a4);
  c[ImGuiCol_Separator] = color(0x373e48);
  c[ImGuiCol_ResizeGrip] = color(0xd9bc83, .4f);
  c[ImGuiCol_TextSelectedBg] = color(0x735d37, .65f);
}
void panel_header(const char *title, const char *detail) {
  auto p = ImGui::GetCursorScreenPos();
  auto *draw = ImGui::GetWindowDrawList();
  float width = ImGui::GetContentRegionAvail().x;
  draw->AddRectFilled({p.x - 12, p.y - 12}, {p.x + width + 12, p.y + 22},
                      ImGui::GetColorU32(ImGuiCol_ChildBg));
  draw->AddLine({p.x - 12, p.y + 22}, {p.x + width + 12, p.y + 22}, ImGui::GetColorU32(ImGuiCol_Border));
  ImGui::TextUnformatted(title);
  if (detail[0]) {
    float text_width=ImGui::CalcTextSize(detail).x;
    if(width>ImGui::CalcTextSize(title).x+text_width+24){
      ImGui::SameLine();ImGui::SetCursorPosX(ImGui::GetWindowWidth()-text_width-12);
      ImGui::TextDisabled("%s", detail);
    }
  }
  ImGui::Dummy({0, 12});
}
bool primary_button(const char *label) {
  ImGui::PushStyleColor(ImGuiCol_Border, ImGui::GetStyleColorVec4(ImGuiCol_CheckMark));
  bool hit = ImGui::Button(label);
  ImGui::PopStyleColor();
  return hit;
}
} // namespace studio::ui

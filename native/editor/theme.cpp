#include "theme.hpp"
#include <algorithm>
namespace studio::ui {
bool tool_button(const char *label, int icon, bool selected) {
  bool hit = ImGui::InvisibleButton(label, {std::max(48.f,ImGui::GetContentRegionAvail().x), 32});
  auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  auto *draw = ImGui::GetWindowDrawList();
  ImU32 color = selected ? IM_COL32(231, 204, 151, 255) : IM_COL32(154, 171, 192, 255);
  draw->AddRectFilled(a, b,
                      selected                 ? IM_COL32(76, 70, 59, 255)
                      : ImGui::IsItemHovered() ? IM_COL32(53, 59, 69, 255)
                                               : IM_COL32(37, 44, 54, 255),
                      3);
  draw->AddRect(a, b, IM_COL32(64, 74, 89, 255), 3);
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
  draw->AddText({a.x + 28, a.y + 7}, color, label);
  return hit;
}
static ImVec4 color(unsigned hex, float alpha = 1) {
  return {float((hex >> 16) & 255) / 255, float((hex >> 8) & 255) / 255, float(hex & 255) / 255,
          alpha};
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
                      IM_COL32(40, 45, 52, 255));
  draw->AddLine({p.x - 12, p.y + 22}, {p.x + width + 12, p.y + 22}, IM_COL32(55, 62, 72, 255));
  ImGui::PushFont(nullptr, 12);
  ImGui::TextColored({.8f, .84f, .9f, 1}, "%s", title);
  if (detail[0]) {
    float text_width=ImGui::CalcTextSize(detail).x;
    if(width>ImGui::CalcTextSize(title).x+text_width+24){
      ImGui::SameLine();ImGui::SetCursorPosX(ImGui::GetWindowWidth()-text_width-12);
      ImGui::TextDisabled("%s", detail);
    }
  }
  ImGui::PopFont();
  ImGui::Dummy({0, 12});
}
bool primary_button(const char *label) {
  ImGui::PushStyleColor(ImGuiCol_Button, color(0xd8bb84));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color(0xeed4a4));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, color(0xc6a76e));
  ImGui::PushStyleColor(ImGuiCol_Text, color(0x252a31));
  bool hit = ImGui::Button(label);
  ImGui::PopStyleColor(4);
  return hit;
}
} // namespace studio::ui

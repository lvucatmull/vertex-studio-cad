#pragma once
#include "imgui.h"
#include <string>
namespace studio::ui {
void apply_theme(const std::string &font_path);
void appearance(bool dark,int accent,float ui_scale,float font_scale);
void panel_header(const char *title, const char *detail = "");
bool primary_button(const char *label);
bool tool_button(const char *label, int icon, bool selected);
} // namespace studio::ui

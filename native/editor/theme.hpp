#pragma once
#include "imgui.h"
#include <string>
namespace studio::ui {
void apply_theme(const std::string &font_path);
void panel_header(const char *title, const char *detail = "");
bool primary_button(const char *label);
bool tool_button(const char *label, int icon, bool selected);
} // namespace studio::ui

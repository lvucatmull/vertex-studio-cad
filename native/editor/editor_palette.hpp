#pragma once
#include "imgui.h"
namespace studio {
inline ImU32 viewport_accent(){auto c=ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);if(c.x*.2126f+c.y*.7152f+c.z*.0722f<.5f){c.x=(c.x+1)*.5f;c.y=(c.y+1)*.5f;c.z=(c.z+1)*.5f;}return ImGui::ColorConvertFloat4ToU32(c);}
inline const char *channels[] = {"Translate X", "Translate Y", "Translate Z",
                                 "Rotate X",    "Rotate Y",    "Rotate Z",
                                 "Scale X",     "Scale Y",     "Scale Z"};
inline const char *tools[] = {"Move", "Rotate", "Scale"};
inline const ImU32 rgb[] = {IM_COL32(255, 70, 70, 255), IM_COL32(60, 235, 105, 255),
                            IM_COL32(65, 130, 255, 255)};
} // namespace studio

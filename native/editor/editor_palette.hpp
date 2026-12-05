#pragma once
#include "imgui.h"
namespace studio {
inline const char *channels[] = {"Translate X", "Translate Y", "Translate Z",
                                 "Rotate X",    "Rotate Y",    "Rotate Z",
                                 "Scale X",     "Scale Y",     "Scale Z"};
inline const char *tools[] = {"Move", "Rotate", "Scale"};
inline const ImU32 rgb[] = {IM_COL32(255, 70, 70, 255), IM_COL32(60, 235, 105, 255),
                            IM_COL32(65, 130, 255, 255)};
} // namespace studio

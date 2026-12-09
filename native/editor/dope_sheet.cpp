#include "editor.hpp"
#include <algorithm>
namespace studio {
void Editor::dope_sheet(float width,float height) {
  auto &d=engine.document;
  auto &io=ImGui::GetIO();
  ImGui::TextDisabled("Shift: select keys | Drag: retime | Esc: cancel");
  if(dope_dragging) {
    if(ImGui::IsKeyPressed(ImGuiKey_Escape) || io.AppFocusLost) {
      command({{"op","cancelDrag"}}); dope_dragging=false;
    } else {
      int delta=int(std::round((io.MousePos.x-dope_start.x)/(width-225)*(d.end-1)));
      try {
        engine.command({{"op","previewEdit"},{"command",{{"op","retime"},{"keys",dope_origin},{"delta",delta}}}});
        dope_delta=delta; asset.pose(d); status="Retime preview";
      } catch(const std::exception &e) {
        // Invalid destinations must not commit a previous valid preview.
        command({{"op","cancelDrag"}}); command({{"op","beginEdit"}});
        dope_delta=0; status=e.what();
      }
      if(!ImGui::IsMouseDown(0)) {
        command({{"op","endDrag"}}); dope_dragging=false;
        dope_selection=dope_origin;
        for(auto &r:dope_selection) r["frame"]=r["frame"].get<int>()+dope_delta;
        if(save_recovery) save_recovery(d.save().dump());
      }
    }
  }
  ImGui::BeginChild("Dope rows",{width,height},true);
  auto ruler=ImGui::GetCursorScreenPos();auto *ruler_draw=ImGui::GetWindowDrawList();
  float span=std::max(1.f,width-225);
  for(int i=0;i<=8;i++){float x=ruler.x+200+span*i/8;auto label=std::to_string(1+int((d.end-1)*i/8.f));ruler_draw->AddText({x-4,ruler.y},ImGui::GetColorU32(ImGuiCol_TextDisabled),label.c_str());}
  ImGui::Dummy({width-30,ImGui::GetTextLineHeight()+8});ImGui::Separator();
  const char *labels[]={"TX","TY","TZ","RX","RY","RZ","SX","SY","SZ"};
  for(int j=0;j<int(d.joints.size());++j) for(int c=0;c<9;++c) {
    auto &keys=d.curve(j,c).keys;
    if(keys.empty()) continue;
    auto start=ImGui::GetCursorScreenPos();
    ImGui::Text("%s / %s",d.joints[j].name.c_str(),labels[c]);
    auto *draw=ImGui::GetWindowDrawList();
    draw->AddLine({start.x+200,start.y+10},{start.x+width-25,start.y+10},ImGui::GetColorU32(ImGuiCol_Border));
    float current=start.x+200+(d.frame-1.f)/(d.end-1)*(width-225);
    draw->AddLine({current,start.y},{current,start.y+ImGui::GetTextLineHeight()+6},ImGui::GetColorU32(ImGuiCol_CheckMark));
    for(auto &k:keys) {
      Json ref={{"joint",j},{"channel",c},{"frame",k.frame}};
      bool selected=std::find(dope_selection.begin(),dope_selection.end(),ref)!=dope_selection.end();
      ImVec2 p{start.x+200+(k.frame-1.f)/(d.end-1)*(width-225),start.y+10};
      draw->AddQuadFilled({p.x,p.y-5},{p.x+5,p.y},{p.x,p.y+5},{p.x-5,p.y},ImGui::GetColorU32(selected?ImGuiCol_CheckMark:ImGuiCol_TextDisabled));
      widgets["Dope "+std::to_string(j)+" "+std::to_string(c)+" "+std::to_string(k.frame)]={p.x-6,p.y-6,12,12};
      if(!dope_dragging && ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered() && std::hypot(io.MousePos.x-p.x,io.MousePos.y-p.y)<8) {
        if(io.KeyShift) {
          auto it=std::find(dope_selection.begin(),dope_selection.end(),ref);
          if(it==dope_selection.end()) dope_selection.push_back(ref); else dope_selection.erase(it);
        } else if(!selected) dope_selection=Json::array({ref});
        if(!dope_selection.empty()) {
          playing=false; dope_origin=dope_selection; dope_start=io.MousePos; dope_delta=0;
          command({{"op","beginEdit"}}); dope_dragging=true;
        }
      }
    }
    ImGui::Dummy({width-30,5});
  }
  ImGui::EndChild();
}
}

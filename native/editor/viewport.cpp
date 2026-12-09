#include "editor.hpp"
#include "editor_palette.hpp"
#include <algorithm>
#include <cstdio>
#include <tuple>
#include <limits>
#include "../core/graphics.hpp"
#include "../core/rendering.hpp"
namespace studio {
void Editor::viewport(ImVec2 size) {
  using namespace viewmath;
  auto &d = engine.document;
  auto &io = ImGui::GetIO();
  bool modeling_active=modeling_open&&(active_feature==Modeling||placements[Modeling].detached)&&!joint_create_mode;
  auto origin = ImGui::GetCursorScreenPos();
  auto list = ImGui::GetWindowDrawList();
  bool hovered = !input_locked && ImGui::IsWindowHovered() && io.MousePos.x >= origin.x &&
                 io.MousePos.y >= origin.y && io.MousePos.x < origin.x + size.x &&
                 io.MousePos.y < origin.y + size.y;
  // ImGui coordinates are logical pixels (macOS points), independent of backing DPI.
  // Keep browser zoom and numeric/text editing shortcuts owned by their hosts.
  if (hovered && !select_only && !dragging && !ImGui::IsAnyItemActive() &&
      !io.WantTextInput && !io.KeyCtrl && !io.KeySuper && !io.KeyAlt) {
    bool smaller = ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract);
    bool larger = ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd);
    if (smaller != larger) handle_scale = std::clamp(handle_scale + (larger ? .1f : -.1f), .5f, 2.f);
  }
  if (view_camera<0 && !dragging && hovered && ImGui::IsMouseDragging(1)) {
    d.camera[0] += io.MouseDelta.x * .006f;
    d.camera[1] = std::clamp(d.camera[1] + io.MouseDelta.y * .006f, -1.25f, 1.25f);
  }
  if (view_camera<0 && !dragging && hovered && io.MouseWheel)
    d.camera[2] = std::clamp(d.camera[2] - io.MouseWheel * .4f, 2.f, 30.f);
  ViewCamera camera(d.camera,asset.center,origin.x,origin.y,size.x,size.y);
  if(view_camera>=int(d.cameras.size()))view_camera=-1;
  if(view_camera>=0){
    float gw=size.x,gh=size.y;
    if(resolution_gate){if(gw/gh>16.f/9)gw=gh*16.f/9;else gh=gw*9.f/16;}
    float gx=origin.x+(size.x-gw)*.5f,gy=origin.y+(size.y-gh)*.5f;
    camera=ViewCamera(camera_pose(d.cameras[view_camera],d.frame),gx,gy,gw,gh);

  }
  viewport_projection={{"matrix",camera.matrix},{"gate",{camera.x,camera.y,camera.width,camera.height}},{"camera",view_camera}};
  auto project = [&](std::array<float,3> p) { return camera.project(p); };
  int selected = engine.selected;
  constexpr int segments = 128;
  auto rig = evaluated_rig(d);
  RigDrawing snapshot;
  auto update_rig = [&] {
    snapshot=rig_drawing(d,camera,selected,handle_scale,axis_space==1 && tool!=2);points.clear();axes.clear();
    for(auto p:snapshot.points)points.push_back({p[0],p[1]});
    for(auto &a:snapshot.axes){std::array<ImVec2,3> out;for(int c=0;c<3;c++)out[c]={a[c][0],a[c][1]};axes.push_back(out);}
  };
  auto update_rings = [&] {
    snapshot=rig_drawing(d,camera,selected,handle_scale,axis_space==1 && tool!=2);rig=evaluated_rig(d);
    for(int a=0;a<3;a++){rings[a].clear();ring_depths[a].clear();for(auto q:snapshot.rings[a]){rings[a].push_back({q[0],q[1]});ring_depths[a].push_back(q[2]);}}
  };
  auto plane = [&](int a){ return snapshot.planes[a]; };
  auto angle = [](const auto &p,ImVec2 mouse){return rotation_pointer_angle(p,mouse.x,mouse.y);};
  ring_radius_pixels=48.f*handle_scale;
  update_rig();update_rings();
  auto segment_distance = [](ImVec2 p, ImVec2 a, ImVec2 b) {
    float x = b.x - a.x, y = b.y - a.y;
    float t = std::clamp(((p.x - a.x) * x + (p.y - a.y) * y) /
                         std::max(x * x + y * y, .001f), 0.f, 1.f);
    return std::hypot(p.x - a.x - t * x, p.y - a.y - t * y);
  };
  hover_axis = -1;
  if (!joint_create_mode && !modeling_active && !select_only && !dragging && hovered && show_rig) {
    float best = 8, best_depth = std::numeric_limits<float>::max();
    for (int a = 0; a < 3; a++) {
      float distance = 10000;
      float depth = std::numeric_limits<float>::max();
      if (tool == 1) {
        if (!std::isfinite(angle(plane(a), io.MousePos))) continue;
        for (int i = 1; i <= segments; i++) {
          float candidate = segment_distance(io.MousePos, rings[a][i-1], rings[a][i]);
          if (candidate < distance) {
            distance = candidate;
            depth = (ring_depths[a][i-1] + ring_depths[a][i]) * .5f;
          }
        }
      } else {
        auto base = points[selected], tip = axes[selected][a];
        // Leave the joint center available for point selection.
        ImVec2 from{base.x + (tip.x-base.x)*.22f, base.y + (tip.y-base.y)*.22f};
        distance = segment_distance(io.MousePos, from, tip);
      }
      // Within the visible stroke footprint, the frontmost crossing owns the hit.
      // Outside that footprint choose the closest stroke, retaining an 8-point hit halo.
      bool wins = tool == 1 ? distance < 8 &&
        (hover_axis < 0 || (distance <= 2.5f && best <= 2.5f ? depth < best_depth : distance < best)) : distance < best;
      if (wins) { best = distance; best_depth = depth; hover_axis = a; }
    }
  }
  if (dragging) {
    if (!ImGui::IsMousePosValid() || io.AppFocusLost) {
      // Native mouse-leave/focus events use -FLT_MAX as an unavailable pointer.
      // Keep the last valid preview rather than applying that sentinel as a delta.
      command({{"op", "endDrag"}});
      dragging = false;
    } else if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
      command({{"op", "cancelDrag"}});
      dragging = false;
    } else {
      float amount = 0;
      if (drag_tool == 1) {
        float next = angle(drag_plane, io.MousePos);
        if (std::isfinite(next)) {
          drag_amount += std::remainder(next - drag_angle, 2.f * kPi) * 180.f / kPi;
          drag_angle = next;
        }
        amount = drag_amount;
      } else {
        float delta = ((io.MousePos.x - drag_start.x) * drag_direction.x +
                       (io.MousePos.y - drag_start.y) * drag_direction.y) / drag_length;
        // Move uses the actual projected local unit, including parent scale.
        amount = drag_tool == 0 ? delta : delta * .01f;
      }
      command({{"op", "drag"}, {"joint", drag_joint}, {"axis", drag_axis},
               {"tool", tools[drag_tool]}, {"world",drag_world},{"snap",drag_snap}, {"amount", std::clamp(amount, -999.f, 999.f)}});
      if (!ImGui::IsMouseDown(0)) {
        command({{"op", "endDrag"}});
        dragging = false;
      }
    }
    update_rig();
    update_rings();
  } else if (!joint_create_mode && hovered && show_rig && ImGui::IsMouseClicked(0)) {
    if (hover_axis >= 0) {
      drag_axis = hover_axis;
      drag_tool = tool;
      drag_world=axis_space==1 && tool!=2;
      drag_snap=tool==0 && move_snap?move_step:tool==1 && rotate_snap?rotate_step:0;
      drag_joint = selected;
      drag_start = io.MousePos;
      drag_plane = plane(drag_axis);
      drag_angle = angle(drag_plane, io.MousePos);
      drag_amount = 0;
      auto base = project(rig[selected].position);
      auto p=local_axis_tip(d,selected,drag_axis);
      if(drag_world){p=rig[selected].position;p[drag_axis]+=1;}
      auto tip = tool == 0 ? project(p) : std::array<float,3>{axes[selected][drag_axis].x, axes[selected][drag_axis].y, 1};
      drag_direction = {tip[0]-base[0], tip[1]-base[1]};
      float length = std::hypot(drag_direction.x, drag_direction.y);
      drag_length = tool == 0 ? std::max(length * length, .001f) : std::max(length, 1.f);
      command({{"op", "beginDrag"}});
      dragging = true;
      playing = false;
    } else {
      float best = 13;
      for (size_t j = 0; j < points.size(); j++) {
        float dist = std::hypot(io.MousePos.x - points[j].x, io.MousePos.y - points[j].y);
        if (dist < best) { best = dist; selected = j; }
      }
      engine.selected = selected;
      update_rings();
    }
  }
  list->PushClipRect(origin, {origin.x + size.x, origin.y + size.y}, true);
  list->AddRectFilled(origin, {origin.x + size.x, origin.y + size.y}, IM_COL32(24, 30, 38, 255));
  for (int i = 0; i < 12; i++) {
    float x = origin.x + size.x * i / 12;
    list->AddLine({x, origin.y}, {x, origin.y + size.y}, IM_COL32(37, 46, 58, 255));
    float y = origin.y + size.y * i / 12;
    list->AddLine({origin.x, y}, {origin.x + size.x, y}, IM_COL32(37, 46, 58, 255));
  }
  auto previous_flags=list->Flags;
  auto drawing=paint_scene(list,camera,true);
  if(joint_create_mode){
    auto rests=d.rest_world();int parent=std::clamp(joint_parent,-1,int(d.joints.size())-1);
    auto preview=joint_position;
    if(!joint_world&&parent>=0)preview=point(rests[parent],preview);
    if(parent>=0)preview=point(d.world[parent],point(inverse(rests[parent]),preview));
    if(hovered&&ImGui::IsMouseClicked(0)&&!ImGui::IsAnyItemActive()){
      auto inv=inverse(camera.matrix);
      auto unproject=[&](float z){std::array<float,3> p{2*(io.MousePos.x-camera.x)/camera.width-1,1-2*(io.MousePos.y-camera.y)/camera.height,z};float w=inv[3]*p[0]+inv[7]*p[1]+inv[11]*p[2]+inv[15];auto q=point(inv,p);for(auto &v:q)v/=w;return q;};
      auto a=unproject(-1),b=unproject(1);float dz=b[2]-a[2];
      if(std::abs(dz)>1e-6f){float t=(preview[2]-a[2])/dz;if(t>=0){for(int k=0;k<3;k++)preview[k]=a[k]+t*(b[k]-a[k]);auto local=parent<0?preview:point(inverse(d.world[parent]),preview);joint_position=joint_world&&parent>=0?point(rests[parent],local):local;status="Preview placed. Confirm with Create at position in Rig panel.";}}
      else status="View is parallel to placement plane. Enter XYZ in Rig panel.";
    }
    auto q=project(preview);auto color=viewport_accent();
    if(q[2]>0){list->AddCircle({q[0],q[1]},9,color,24,2);list->AddText({q[0]+12,q[1]},color,"Joint preview");if(parent>=0){auto p=project(point(d.world[parent],{0,0,0}));list->AddLine({p[0],p[1]},{q[0],q[1]},color,1);}}
    list->AddText({origin.x+12,origin.y+36},color,"CREATE JOINT | click: preview XY | Rig panel: Create | Esc: finish");
    if(!io.WantTextInput&&ImGui::IsKeyPressed(ImGuiKey_Escape))joint_create_mode=false;
  }
  if(view_camera>=0&&resolution_gate)list->AddRect({camera.x,camera.y},{camera.x+camera.width,camera.y+camera.height},IM_COL32(225,190,110,255));
  auto &projected=drawing.vertices;
  if(modeling_active){
    int hit=-1;float distance=9,depth=1e9;
    for(int i=0;i<int(projected.size());i++){auto q=projected[i];float r=std::hypot(q[0]-io.MousePos.x,q[1]-io.MousePos.y);if(r<distance||(r==distance&&q[2]<depth)){distance=r;depth=q[2];hit=i;}}
    if(hovered&&ImGui::IsMouseClicked(0)&&hit>=0&&!vertex_editing)vertex_selected=hit;
    if(vertex_selected>=0&&vertex_selected<int(projected.size())){auto q=projected[vertex_selected];list->AddCircleFilled({q[0],q[1]},5,IM_COL32(100,240,225,255));list->AddText({q[0]+8,q[1]},IM_COL32_WHITE,("v"+std::to_string(vertex_selected)).c_str());}
  }
  list->Flags = previous_flags;
  if(pose_ghosts&&!playing&&!dragging){
    for(int direction:{-1,1}){int f=int(std::round(d.frame))+direction*ghost_spacing;if(f<1||f>d.end)continue;auto pose=d.review_pose(f);auto color=direction<0?IM_COL32(100,170,255,110):IM_COL32(130,235,160,110);
      for(size_t j=0;j<pose.size();j++){auto a=project({pose[j][12],pose[j][13],pose[j][14]});if(a[2]<=0)continue;list->AddCircle({a[0],a[1]},3,color);int parent=d.joints[j].parent;if(parent>=0){auto b=project({pose[parent][12],pose[parent][13],pose[parent][14]});if(b[2]>0)list->AddLine({a[0],a[1]},{b[0],b[1]},color,1);}}
    }
  }
  if (show_rig) {
    for (size_t j = 0; j < points.size(); j++) {
      int parent = d.joints[j].parent;
      if (parent >= 0)
        list->AddLine(points[parent], points[j], IM_COL32(255, 204, 100, 255), 2);
      list->AddCircleFilled(points[j], j == size_t(selected) ? 6 : 4,
                            j == size_t(selected) ? IM_COL32_WHITE : IM_COL32(255, 204, 100, 255));
    }
    if (!select_only && tool == 1) {
      int feedback = dragging ? drag_axis : hover_axis;
      struct Stroke { int axis, segment; float depth; };
      std::vector<Stroke> strokes;
      for (int a=0;a<3;a++) for (int i=1;i<=segments;i++)
        strokes.push_back({a,i,(ring_depths[a][i-1]+ring_depths[a][i])*.5f});
      std::stable_sort(strokes.begin(),strokes.end(),[](auto a,auto b){return a.depth>b.depth;});
      float center_depth = project(rig[selected].position)[2];
      // All ordinary strokes are depth sorted; the captured/hovered axis is painted last.
      for (int pass=0;pass<2;pass++) for (auto s:strokes) {
        bool focused = s.axis == feedback;
        if (focused != (pass == 1)) continue;
        bool front = s.depth <= center_depth;
        int alpha = focused ? (front ? 255 : 175) : feedback >= 0 ? (front ? 95 : 35) : (front ? 215 : 60);
        ImU32 color = (rgb[s.axis] & ~IM_COL32_A_MASK) | (ImU32(alpha) << IM_COL32_A_SHIFT);
        auto p=rings[s.axis][s.segment-1],q=rings[s.axis][s.segment];
        float width = focused ? 3.5f : front ? 2.25f : 1.5f;
        if (focused) list->AddLine(p,q,IM_COL32(16,22,30,235),width+3);
        list->AddLine(p,q,color,width);
      }
      if (feedback >= 0) {
        char label[64];
        std::snprintf(label,sizeof(label),dragging ? "%s  %.1f deg" : "%s  Rotate",feedback==0?"X":feedback==1?"Y":"Z",drag_snap>0?std::round(drag_amount/drag_snap)*drag_snap:drag_amount);
        auto p=points[selected];
        ImVec2 at{p.x+ring_radius_pixels+12,p.y-12},text=ImGui::CalcTextSize(label);
        list->AddRectFilled({at.x-6,at.y-4},{at.x+text.x+6,at.y+text.y+4},IM_COL32(16,22,30,245),4);
        list->AddText(at,rgb[feedback],label);
      }
    }
    for (int a = 0; !select_only && tool != 1 && a < 3; a++) {
      bool active = dragging && drag_axis == a, over = hover_axis == a;
      ImU32 color = rgb[a];
      float width = active ? 5.f : over ? 4.f : 2.5f;
      auto base = points[selected], p = axes[selected][a];
      float len = std::max(std::hypot(p.x-base.x,p.y-base.y), .001f);
      ImVec2 u{(p.x-base.x)/len,(p.y-base.y)/len}, n{-u.y,u.x};
      if (active || over) list->AddLine(base,p,IM_COL32(255,255,255,150),width+3);
      list->AddLine(base, p, color, width);
      if (tool == 0)
        list->AddTriangleFilled(p,{p.x-u.x*13+n.x*5,p.y-u.y*13+n.y*5},
                                 {p.x-u.x*13-n.x*5,p.y-u.y*13-n.y*5},color);
      else list->AddRectFilled({p.x-5,p.y-5},{p.x+5,p.y+5},color);
      list->AddText({p.x+7,p.y-7},color,a == 0 ? "X" : a == 1 ? "Y" : "Z");
    }
    if (dragging || hover_axis >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  }
  list->PopClipRect();
  ImGui::Dummy(size);
}
} // namespace studio

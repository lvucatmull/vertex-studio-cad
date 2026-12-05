#include "engine.hpp"
#include "skinning.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
void near(float a, float b) {
  assert(std::abs(a - b) < 1e-4);
}
int main() {
  Engine e;
  Joint root;
  root.name = "root";
  Joint child;
  child.name = "child";
  child.parent = 0;
  child.bind[13] = 2;
  e.document.initialize({root, child});
  e.command({{"op", "poseValue"}, {"joint", 0}, {"channel", 5}, {"value", 90}});
  auto rig = evaluated_rig(e.document);
  near(rig[1].position[0], -2);
  near(rig[1].axes[0][1], 1);
  auto before = e.document.world[1];
  e.command({{"op", "beginDrag"}});
  auto delta = Json{{"op", "drag"}, {"joint", 1}, {"axis", 0}, {"tool", "Move"}, {"amount", .5}};
  e.command(delta);
  near(e.document.world[1][13] - before[13], .5);
  delta["amount"] = 1;
  e.command(delta);
  near(e.document.world[1][13] - before[13], 1);
  assert(e.document.past.size() == 1);
  e.command({{"op", "endDrag"}});
  auto final = e.document.world[1];
  e.command({{"op", "undo"}});
  assert(e.document.world[1] == before);
  near(e.document.posed(0, 5), 90);
  e.command({{"op", "redo"}});
  assert(e.document.world[1] == final);
  e.command({{"op", "localDelta"}, {"joint", 1}, {"axis", 1}, {"tool", "Rotate"}, {"amount", 40}});
  auto axis = evaluated_rig(e.document)[1].axes[1];
  near(axis[0], -1);
  near(axis[1], 0);
  std::vector<float> rest{0, 3, 0}, normal{0, 1, 0}, out(3), nout(3);
  std::vector<std::array<int, 4>> ids{{1, 0, 0, 0}};
  std::vector<std::array<float, 4>> weights{{1, 0, 0, 0}};
  deform_mesh(rest, normal, ids, weights, e.document.skin, out, nout);
  auto p = point(e.document.skin[1], {0, 3, 0});
  for (int a = 0; a < 3; a++)
    near(out[a], p[a]);
  auto file = e.document.save();
  assert(!file.contains("_draft"));
  assert(e.state()["rig"].size() == 2);
  // Preview edits replace a frozen transaction in core, not a UI-owned document.
  e.command({{"op","poseKey"}});
  auto key_before = e.document.joints[1].channels[3].keys;
  auto history_before = e.document.past.size();
  e.command({{"op","beginEdit"}});
  for (float value : {12.f,24.f})
    e.command({{"op","previewEdit"},{"command",{{"op","keyEdit"},{"joint",1},{"channel",3},{"from",1},{"value",value}}}});
  assert(e.document.past.size() == history_before+1);
  near(e.document.joints[1].channels[3].keys[0].value,24);
  e.command({{"op","endDrag"}});
  e.command({{"op","undo"}});
  near(e.document.joints[1].channels[3].keys[0].value,key_before[0].value);
  e.command({{"op","playbackRange"},{"first",12},{"last",24}});
  e.document.frame = 24;
  e.playing = true;
  e.command({{"op","tick"},{"delta",2.f/e.document.fps}});
  near(e.document.frame,13);
  bool invalid_range = false;
  try { e.command({{"op","playbackRange"},{"first",24},{"last",12}}); }
  catch (...) { invalid_range = true; }
  assert(invalid_range && e.playback_range[0] == 12);
  e.command({{"op","playbackRange"},{"first",1},{"last",e.document.end}});
  e.command({{"op","seek"},{"frame",e.document.end}});
  for (int i=0;i<5;i++) e.command({{"op","tick"},{"delta",.25f/e.document.fps}});
  near(e.document.frame,1.25f);
  assert(e.state()["playing"] == true);
  auto project = e.document.save();
  Document reopened;
  reopened.initialize(e.document.joints);
  reopened.load(project);
  assert(reopened.save() == project);
  std::cout << "PASS core: parent-relative local axes/move/rotation, live drag snapshots, one-step "
               "undo/redo with preexisting draft, skinning arena, platform-free API/project\n";
}

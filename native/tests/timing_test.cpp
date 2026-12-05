#include "../core/engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main() {
 Engine e; e.document.initialize({Joint{"root"},Joint{"hand"}});
 auto &d=e.document;
 d.joints[0].channels[0].keys={{10,0},{20,1},{40,2}};
 d.joints[1].channels[3].keys={{10,2},{50,4}};
 d.draft[{1,4}]=17;
 auto original=d.save();
 Json selection=Json::array({{{"joint",0},{"channel",0},{"frame",10}},{{"joint",0},{"channel",0},{"frame",20}},{{"joint",1},{"channel",3},{"frame",10}}});
 auto move=[&](int delta){return Json{{"op","retime"},{"keys",selection},{"delta",delta}};};
 e.command({{"op","beginEdit"}});
 e.command({{"op","previewEdit"},{"command",move(3)}});
 e.command({{"op","previewEdit"},{"command",move(10)}});
 assert(d.joints[0].channels[0].keys[0].frame==20);
 assert(d.joints[1].channels[3].keys[1].frame==50);
 assert(d.past.size()==1);
 e.command({{"op","cancelDrag"}}); assert(d.save()==original && d.past.empty());
 for(int delta:{20,-10,100}) {try {d.command(move(delta)); assert(false);} catch(const std::exception &) {} assert(d.save()==original && d.past.empty());}
 d.command(move(10)); assert(d.past.size()==1);
 assert(d.draft.at({1,4})==17);
 auto edited=d.save(); d.command({{"op","undo"}}); assert(d.save()==original);
 d.command({{"op","redo"}}); assert(d.save()==edited);
 std::cout<<"PASS timing Spec: overlapping group move, cross-joint selection, unselected invariance, collision/range atomicity, preview cancellation, single undo/redo\n";
}

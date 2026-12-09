#include "engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
  Engine engine;Joint root;root.name="root";engine.document.initialize({root});
  engine.command({{"op","poseValue"},{"joint",0},{"channel",0},{"value",.42}});
  auto before=engine.document.history_state();auto draft=engine.document.draft;
  engine.command({{"op","renderSettings"},{"settings",{{"mode","Wireframe"}}}});
  assert(engine.document.draft==draft);assert(engine.document.rendering["mode"]=="Wireframe");
  assert(engine.document.past.size()==1);engine.command({{"op","undo"}});
  assert(engine.document.history_state()==before);engine.command({{"op","redo"}});
  assert(engine.document.draft==draft);assert(engine.document.rendering["mode"]=="Wireframe");
  auto lights=engine.document.lights;lights[0]["intensity"]=.7;
  engine.command({{"op","lights"},{"lights",lights}});assert(engine.document.draft==draft);
  auto valid=engine.document.history_state();auto undo=engine.document.past.size();
  try{engine.command({{"op","renderSettings"},{"settings",{{"ambient",-20}}}});assert(false);}catch(const std::exception&){}
  assert(engine.document.history_state()==valid&&engine.document.past.size()==undo);
  std::cout<<"PASS workspace: detached rendering/light edits preserve draft, undo/redo and atomic rejection\n";
}

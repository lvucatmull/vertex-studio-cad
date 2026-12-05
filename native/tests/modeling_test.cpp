#include "../core/engine.hpp"
#include "../core/skinning.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
  Engine e;Joint root;root.name="root";root.bind=identity();e.document.initialize({root});e.document.vertex_count=3;
  auto baseline=e.document.save();
  e.command({{"op","beginEdit"}});
  for(float x:{.2f,.5f})e.command({{"op","previewEdit"},{"command",{{"op","vertexOffset"},{"vertex",1},{"offset",{x,0,0}}}}});
  assert(e.document.past.size()==1);e.command({{"op","endDrag"}});auto edited=e.document.save();
  e.command({{"op","undo"}});assert(e.document.save()==baseline);e.command({{"op","redo"}});assert(e.document.save()==edited);
  Document reopened;reopened.initialize({root});reopened.vertex_count=3;reopened.load(edited);assert(reopened.save()==edited);
  for(auto bad:std::vector<Json>{{{"op","vertexOffset"},{"vertex",3},{"offset",{1,0,0}}},{{"op","vertexOffset"},{"vertex",0},{"offset",{101,0,0}}}}){auto state=e.state();try{e.command(bad);assert(false);}catch(const std::exception&){}assert(e.state()==state);}
  auto legacy=baseline;legacy.erase("vertexOffsets");reopened.load(legacy);assert(reopened.vertex_offsets.empty());
  e.command({{"op","beginEdit"}});e.command({{"op","previewEdit"},{"command",{{"op","vertexOffset"},{"vertex",0},{"offset",{0,.5,0}}}}});e.command({{"op","cancelDrag"}});assert(e.document.save()==edited);
  std::cout<<"PASS modeling: atomic bounds, one-step preview history, undo/redo, cancellation, legacy and project roundtrip\n";
}

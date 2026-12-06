#include "../core/imports.hpp"
#include "../core/engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
 Engine e;auto &d=e.document;d.initialize({Joint{"root"}});d.vertex_count=3;d.end=288;
 e.command({{"op","poseKey"}});e.command({{"op","createCamera"}});e.command({{"op","layerCreate"}});e.command({{"op","layerSelect"},{"index",-1}});auto original=d.save();
 Json mesh={{"name","root"},{"positions",{0,1,0,1,1,0,0,2,0}},{"normals",{0,0,1,0,0,1,0,0,1}},{"indices",{0,1,2}},{"colors",{.8,.2,.1}}};
 e.command({{"op","importModel"},{"mesh",mesh}});assert(d.imports.size()==1&&d.imports[0]["name"]=="root_2"&&d.joints.size()==2&&d.vertex_count==6);
 auto imported=d.save();assert(imported["joints"][0]==original["joints"][0]&&imported["cameras"]==original["cameras"]&&d.end==288&&e.playback_range[1]==96);
 e.command({{"op","undo"}});assert(d.save()==original&&d.joints.size()==1&&d.vertex_count==3);
 e.command({{"op","redo"}});assert(d.save()==imported&&d.joints.size()==2&&d.vertex_count==6);
 e.command({{"op","importModel"},{"mesh",mesh}});assert(d.imports[1]["name"]=="root_3");
 auto before=d.save();auto past=d.past.size();auto bad=mesh;bad["indices"]={0,1,99};try{e.command({{"op","importModel"},{"mesh",bad}});assert(false);}catch(...){}assert(d.save()==before&&d.past.size()==past);
 e.command({{"op","poseValue"},{"joint",0},{"channel",0},{"value",1}});auto draft=d.draft;try{e.command({{"op","importModel"},{"mesh",mesh}});assert(false);}catch(...){}assert(d.draft==draft&&d.save()==before);
 e.command({{"op","seek"},{"frame",1}});Document reopened;reopened.initialize({Joint{"root"}});reopened.vertex_count=3;reopened.load(before);assert(reopened.save()==before&&reopened.vertex_count==9);
 auto invalid=before;invalid["imports"][0]["normals"][0]="bad";auto stable=reopened.save();try{reopened.load(invalid);assert(false);}catch(...){}assert(reopened.save()==stable);
 std::cout<<"PASS embedded import: atomic validation, collision naming, timing/camera/key preservation, undo/redo, draft guard and path-independent reload\n";
}

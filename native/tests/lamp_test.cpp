#include "document.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
int main(){
 Document d;std::vector<Joint> joints;
 for(auto name:{"LampRoot_JNT","LowerArm_JNT","Elbow_JNT","Shade_JNT","Letter_I_JNT"}){Joint j;j.name=name;joints.push_back(j);}
 d.initialize(joints);d.model="lamp-stage-rigged";d.command({{"op","lampAction"}});
 assert(d.end==288&&d.fps==24);assert(d.joints[0].channels[0].keys.size()==11);
 d.command({{"op","seek"},{"frame",142}});assert(d.posed(0,1)==3.2f);
 d.command({{"op","seek"},{"frame",166}});assert(d.posed(0,0)==4.8f&&d.posed(0,1)==1.72f);
 auto original=d.save();d.command({{"op","lampAction"},{"approach",90},{"apex",132},{"landing",160}});
 assert(d.joints[0].channels[1].keys[6].frame==132);d.command({{"op","undo"}});assert(d.save()==original);
 try{d.command({{"op","lampAction"},{"apex",100}});assert(false);}catch(...){}assert(d.save()==original);
 Document reopened;reopened.initialize(joints);reopened.model=d.model;reopened.load(original);assert(reopened.save()==original);
 for(int f=1;f<=288;f++){d.command({{"op","seek"},{"frame",f}});for(auto &m:d.skin)for(float v:m)assert(std::isfinite(v));}
 std::cout<<"Lamp: editable approach/apex/landing, retime, undo, roundtrip and 288 evaluations passed\n";
}

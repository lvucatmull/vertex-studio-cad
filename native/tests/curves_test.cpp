#include "../core/engine.hpp"
#include <cassert>
#include <iostream>
using namespace studio;
static void near(float a,float b){assert(std::abs(a-b)<.001f);}
int main(){
 Engine e;auto &d=e.document;d.initialize({Joint{"root"}});
 auto &ch=d.joints[0].channels[0];ch.keys={{1,0,"cubic",0,2},{11,10,"linear",0,0}};
 near(evaluate(ch,1),0);near(evaluate(ch,11),10);near(evaluate(ch,-1),0);near(evaluate(ch,20),10);near(evaluate(ch,6),7.5);
 float eps=.001f;near((evaluate(ch,1+eps)-evaluate(ch,1))/eps,2);
 auto base=d.save();d.command({{"op","keyEdit"},{"joint",0},{"channel",0},{"from",1},{"outSlope",-1}});
 auto edited=d.save();d.command({{"op","undo"}});assert(d.save()==base);d.command({{"op","redo"}});assert(d.save()==edited);
 Document reopened=d;reopened.load(edited);near(evaluate(reopened.joints[0].channels[0],6),3.75);
 auto old=base;old["version"]=1;for(auto &j:old["joints"])for(auto &c:j["channels"])for(auto &k:c["keys"]){k.erase("inSlope");k.erase("outSlope");k["mode"]="linear";}
 reopened.load(old);near(evaluate(reopened.joints[0].channels[0],6),5);
 for(auto mode:{"linear","smooth","step"}) {auto c=Channel{};c.keys={{1,0,mode},{11,10}};near(evaluate(c,6),std::string(mode)=="step"?0:5);}
 try{d.command({{"op","keyEdit"},{"joint",0},{"channel",0},{"from",1},{"inSlope",10001}});assert(false);}catch(const std::exception &){}assert(d.save()==edited);
 auto baseline=d.save();auto history=d.past.size();
 e.command({{"op","beginEdit"}});
 for(float slope:{1.f,2.f,3.f})e.command({{"op","previewEdit"},{"command",{{"op","keyEdit"},{"joint",0},{"channel",0},{"from",11},{"inSlope",slope}}}});
 assert(d.past.size()==history+1);near(evaluate(d.joints[0].channels[0],6),0);
 e.command({{"op","cancelDrag"}});assert(d.save()==baseline && d.past.size()==history);
 reopened.load(old);reopened.command({{"op","keyEdit"},{"joint",0},{"channel",0},{"from",11},{"inSlope",2}});
 assert(reopened.joints[0].channels[0].keys[0].mode=="cubic");near(evaluate(reopened.joints[0].channels[0],6),2.5);
 std::cout<<"PASS cubic Spec: Hermite midpoint, endpoints, derivative, clamp, legacy v1/linear/smooth/step, persistence, atomic invalid slope, undo/redo\n";
}

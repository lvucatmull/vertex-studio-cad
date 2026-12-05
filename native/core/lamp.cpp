#include "document.hpp"
namespace studio {
// An editable blocking pass: ordinary rig channels, never a playback-only simulation.
void build_lamp_action(Document &d,int approach,int apex,int landing){
  if(d.model!="lamp-stage-rigged"||approach<24||apex<=approach+12||landing<=apex+8||landing>250)throw std::runtime_error("Invalid lamp timing");
  d.end=288;d.fps=24;d.name="Articulated lamp / PIXAR landing study";
  for(auto &j:d.joints)for(auto &c:j.channels)c.keys.clear();
  auto key=[&](const char* name,int c,int f,float v,const char* mode="smooth"){
    for(auto &j:d.joints)if(j.name==name){d.upsert(j.channels[c],f,v,mode,true);return;}
    throw std::runtime_error("Lamp rig schema mismatch");
  };
  // Two approach hops then a held anticipation and a larger leap onto the I.
  for(auto [f,x,y]:std::vector<std::array<float,3>>{{1,0,0},{28,1,.7f},{48,2,0},{72,3,.8f},{float(approach),4,0},{float(approach+10),4,0},{float(apex),4.5f,3.2f},{float(landing),4.8f,1.72f},{float(landing+7),4.8f,1.55f},{float(landing+18),4.8f,1.72f},{288,4.8f,1.72f}}){key("LampRoot_JNT",0,int(f),x);key("LampRoot_JNT",1,int(f),y);}
  for(auto [f,lower,elbow,head]:std::vector<std::array<float,4>>{{1,0,0,0},{28,-12,22,-10},{48,10,-18,8},{72,-10,18,-8},{float(approach),15,-25,10},{float(approach+10),28,-48,20},{float(apex),-16,30,-14},{float(landing),18,-32,14},{float(landing+7),30,-50,20},{float(landing+18),0,0,0},{240,0,0,-15},{288,0,0,-15}}){key("LowerArm_JNT",5,int(f),lower);key("Elbow_JNT",5,int(f),elbow);key("Shade_JNT",5,int(f),head);}
  // The letter responds to impact, retaining editable translation and scale tracks.
  key("Letter_I_JNT",7,1,1);key("Letter_I_JNT",7,landing,1);key("Letter_I_JNT",7,landing+7,.90f);key("Letter_I_JNT",7,landing+18,1);
  d.frame=1;d.draft.clear();d.evaluate_scene();
}
}

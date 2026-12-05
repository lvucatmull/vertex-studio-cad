#include "service.hpp"
#include <algorithm>
namespace studio::headless {
namespace {
Json integer(int lo,int hi){return {{"type","integer"},{"minimum",lo},{"maximum",hi}};}
Json schema(Json props,Json required){return {{"type","object"},{"properties",props},{"required",required},{"additionalProperties",false}};}
}
Json Service::tools(){
 Json result=Json::array();
 auto add=[&](const char*n,const char*d,Json p,Json r){result.push_back({{"name",n},{"description",d},{"inputSchema",schema(p,r)}});};
 Json path={{"type","string"},{"minLength",1}};
 add("open","Open a shot inside the configured trust root",{{"path",path}},{"path"});
 for(auto n:{"info","cameras","tracks"})add(n,"Inspect the open shot",Json::object(),Json::array());
 add("rig","Inspect joint hierarchy and evaluated local channels/world matrices at a source frame",{{"frame",integer(1,2400)}},Json::array());
 add("set_local_rule","Set a local translation/rotation lock or independent rotation bounds; locks capture the current evaluated value",{{"joint",integer(0,10000)},{"channel",integer(0,5)},{"locked",{{"type","boolean"}}},{"minEnabled",{{"type","boolean"}}},{"maxEnabled",{{"type","boolean"}}},{"minimum",{{"type","number"}}},{"maximum",{{"type","number"}}}},{"joint","channel"});
 add("set_key","Create or replace a base rig or camera channel key",{{"target",{{"type","string"},{"enum",{"rig","camera"}}}},{"index",integer(0,10000)},{"channel",integer(0,8)},{"frame",integer(1,2400)},{"value",{{"type","number"}}},{"mode",{{"type","string"},{"enum",{"linear","smooth","step","cubic"}}}}},{"target","index","channel","frame","value"});
 add("save","Save a copy atomically; existing paths are never overwritten",{{"path",path}},{"path"});
 Json render={{"path",path},{"width",integer(16,4096)},{"height",integer(16,4096)},{"samples",integer(1,16)},{"shadow_samples",integer(1,16)}};
 auto png=render;png["frame"]=integer(1,2400);add("render_png","Render an exact source frame with the Core CPU ray tracer",png,{"path","frame"});
 render["first"]=integer(1,2400);render["last"]=integer(1,2400);add("render_mov","Render every source frame in the inclusive interval",render,{"path","first","last"});
 return result;
}
RayImage Service::render(int frame,const Json&a){
 auto &d=engine.document;d.command({{"op","seek"},{"frame",frame}});asset.pose(d);
 int w=a.value("width",1920),h=a.value("height",1080);
 ViewCamera c(d.camera,asset.center,0,0,w,h);
 if(d.render_camera>=0)c=ViewCamera(camera_pose(d.cameras.at(d.render_camera),frame),0,0,w,h);
 float floor=1e9;for(size_t i=1;i<asset.rest.size();i+=3)floor=std::min(floor,asset.rest[i]);floor-=.025f;
 return raytrace(c,asset.positions,asset.posed_normals,asset.indices,d.rendering,d.lights,floor,RayOptions{w,h,a.value("samples",4),a.value("shadow_samples",4),true},asset.uv);
}
Json Service::call(const std::string&name,const Json&a){
 auto all=tools();auto tool=std::find_if(all.begin(),all.end(),[&](auto&t){return t["name"]==name;});
 if(tool==all.end())throw std::invalid_argument("Unknown tool: "+name);
 auto s=tool->at("inputSchema");if(!a.is_object())throw std::invalid_argument("Arguments must be an object");
 for(auto&r:s["required"])if(!a.contains(r.get<std::string>()))throw std::invalid_argument("Missing argument: "+r.get<std::string>());
 for(auto it=a.begin();it!=a.end();++it){
  if(!s["properties"].contains(it.key()))throw std::invalid_argument("Unknown argument: "+it.key());
  auto p=s["properties"][it.key()];std::string t=p["type"];
  if((t=="boolean"&&!it->is_boolean())||(t=="string"&&!it->is_string())||(t=="integer"&&!it->is_number_integer())||(t=="number"&&!it->is_number()))throw std::invalid_argument("Invalid type: "+it.key());
  if(p.contains("minimum")&&(*it<p["minimum"]||*it>p["maximum"]))throw std::invalid_argument("Out of bounds: "+it.key());
  if(p.contains("minLength")&&it->get<std::string>().empty())throw std::invalid_argument("Empty path");
  if(p.contains("enum")&&std::find(p["enum"].begin(),p["enum"].end(),*it)==p["enum"].end())throw std::invalid_argument("Invalid choice: "+it.key());
 }
 if(name=="open"){
  auto data=host.read(a.at("path"));std::string model=data.at("model");
  if(model.empty()||model.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos)throw std::runtime_error("Invalid model identifier");
  AssetData next;auto mesh=fs::canonical(host.assets/(model+".glb"));auto relative=mesh.lexically_relative(host.assets);if(relative.empty()||*relative.begin()=="..")throw std::runtime_error("Asset escaped asset root");next.load(mesh.string());
  Engine e;e.document.initialize(next.joints);e.document.vertex_count=next.rest.size()/3;e.document.model=model;e.document.load(data);
  engine=std::move(e);asset=std::move(next);source=host.path(a.at("path")).string();opened=true;return call("info",Json::object());
 }
 if(!opened)throw std::runtime_error("Open a shot first");auto &d=engine.document;
 if(name=="set_local_rule"){auto cmd=a;cmd["op"]="localRule";d.command(cmd);return {{"updated",true},{"joints",d.save()["joints"]}};}
 if(name=="info"){
  int rig=0,camera=0,action=0;
  auto scan=[&](const auto&ch,int&last){for(auto&c:ch){for(size_t k=0;k<c.keys.size();++k){last=std::max(last,c.keys[k].frame);if(k&&(c.keys[k].value!=c.keys[k-1].value||(c.keys[k-1].mode=="cubic"&&(c.keys[k-1].outSlope!=0||c.keys[k].inSlope!=0))))action=std::max(action,c.keys[k].frame);}}};
  for(auto&j:d.joints)scan(j.channels,rig);for(auto&l:d.layer_channels)for(auto&j:l)scan(j,rig);int rigAction=action;action=0;for(auto&c:d.cameras)scan(c.channels,camera);
  return {{"source",source},{"name",d.name},{"model",d.model},{"firstFrame",1},{"lastFrame",d.end},{"fps",d.fps},{"frame",d.frame},{"lastRigKey",rig},{"lastRigActionKey",rigAction},{"lastCameraKey",camera},{"lastCameraActionKey",action},{"renderCamera",d.render_camera}};
 }
 if(name=="rig"){Document sample=d;int f=a.value("frame",int(d.frame));if(f>d.end)throw std::runtime_error("Frame outside shot");sample.command({{"op","seek"},{"frame",f}});Json r=Json::array();for(size_t i=0;i<sample.joints.size();++i){Json values=Json::array();for(int c=0;c<9;c++)values.push_back(sample.posed(i,c));r.push_back({{"index",i},{"name",sample.joints[i].name},{"parent",sample.joints[i].parent},{"values",values},{"world",sample.world[i]}});}return r;}
 if(name=="cameras")return save_cameras(d.cameras);
 if(name=="tracks"){auto saved=d.save();return {{"joints",saved["joints"]},{"layers",saved["layers"]},{"cameras",saved.value("cameras",Json::array())}};}
 if(name=="set_key"){
  int f=a.at("frame"),i=a.at("index"),c=a.at("channel");if(f>d.end)throw std::runtime_error("Frame outside shot");
  Document next=d;next.active_layer=-1;std::string mode=a.value("mode",std::string("linear"));float v=a.at("value");
  if(a.at("target")=="rig"){if(i>=int(next.joints.size()))throw std::runtime_error("Invalid joint");next.require_unlocked(i,c);Document::validate_value(v,c);next.upsert(next.joints[i].channels[c],f,v,mode,true);}
  else{if(i>=int(next.cameras.size())||c>=7)throw std::runtime_error("Invalid camera channel");auto p=camera_pose(next.cameras[i],f);p[c]=v;validate_camera_pose(p);next.upsert(next.cameras[i].channels[c],f,v,mode,true);}
  next.active_layer=d.active_layer;next.evaluate_scene();d=std::move(next);return {{"updated",true},{"frame",f}};
 }
 if(name=="save"){host.save(a.at("path"),d.save());return {{"path",host.path(a.at("path")).string()}};}
 int first=name=="render_png"?a.at("frame").get<int>():a.at("first").get<int>();int last=name=="render_png"?first:a.at("last").get<int>();
 if(last<first||last>d.end)throw std::runtime_error("Invalid inclusive source interval");
 float previous=d.frame;
 try{host.encode(a.at("path"),a.value("width",1920),a.value("height",1080),d.fps,last-first+1,[&](int i){return render(first+i,a);},name=="render_png");}catch(...){d.command({{"op","seek"},{"frame",previous}});throw;}
 d.command({{"op","seek"},{"frame",previous}});
 return {{"path",host.path(a.at("path")).string()},{"firstFrame",first},{"lastFrame",last},{"frames",last-first+1},{"fps",d.fps},{"width",a.value("width",1920)},{"height",a.value("height",1080)},{"renderer","Core CPU raytrace"}};
}
}

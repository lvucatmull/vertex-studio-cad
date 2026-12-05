#include "service.hpp"
#include <iostream>
#include <csignal>
using namespace studio;
using namespace studio::headless;
namespace {
void emit(const Json&j){std::cout<<j.dump()<<'\n'<<std::flush;}
Json error(Json id,int code,const std::string&m){return {{"jsonrpc","2.0"},{"id",id},{"error",{{"code",code},{"message",m}}}};}
bool line(std::string&s){s.clear();char c;while(std::cin.get(c)){if(c=='\n')return true;if(s.size()>=1024*1024)throw std::runtime_error("Request exceeds 1 MiB");s+=c;}return !s.empty();}
void mcp(Service&service){
 bool initialized=false,ready=false;std::string text;
 while(true){
  try{if(!line(text))return;}catch(const std::exception&e){emit(error(nullptr,-32700,e.what()));return;}
  Json q;try{q=Json::parse(text);}catch(...){emit(error(nullptr,-32700,"Parse error"));continue;}
  if(!q.is_object()||q.value("jsonrpc",Json())!="2.0"||!q.contains("method")||!q["method"].is_string()||(q.contains("id")&&!q["id"].is_string()&&!q["id"].is_number()&&!q["id"].is_null())){emit(error(nullptr,-32600,"Invalid Request"));continue;}
  bool notification=!q.contains("id");Json id=q.value("id",Json());std::string method=q["method"];
  if(notification){if(method=="notifications/initialized"&&initialized)ready=true;continue;}
  try{
   Json result;auto p=q.value("params",Json::object());if(!p.is_object())throw std::invalid_argument("Params must be an object");
   if(method=="initialize"){
    if(initialized)throw std::invalid_argument("Already initialized");
    if(!p.contains("protocolVersion")||!p["protocolVersion"].is_string()||!p.contains("capabilities")||!p["capabilities"].is_object()||!p.contains("clientInfo")||!p["clientInfo"].is_object())throw std::invalid_argument("Invalid initialize params");
    if(!p["clientInfo"].contains("name")||!p["clientInfo"]["name"].is_string()||!p["clientInfo"].contains("version")||!p["clientInfo"]["version"].is_string())throw std::invalid_argument("Invalid clientInfo");
    std::string version=p["protocolVersion"];if(version!="2024-11-05"&&version!="2025-03-26"&&version!="2025-06-18"&&version!="2025-11-25")version="2025-06-18";
    result={{"protocolVersion",version},{"capabilities",{{"tools",{{"listChanged",false}}}}},{"serverInfo",{{"name","animation-studio-local"},{"version","1.0.0"}}}};initialized=true;
   }else if(method=="ping")result=Json::object();
   else if(!ready){emit(error(id,-32002,"Initialize and send notifications/initialized first"));continue;}
   else if(method=="tools/list")result={{"tools",Service::tools()}};
   else if(method=="tools/call"){
    if(!p.contains("name")||!p["name"].is_string()||!p.value("arguments",Json::object()).is_object())throw std::invalid_argument("Invalid tool call params");
    auto list=Service::tools();if(std::none_of(list.begin(),list.end(),[&](auto&t){return t["name"]==p["name"];}))throw std::invalid_argument("Unknown tool");
    try{auto data=service.call(p["name"],p.value("arguments",Json::object()));result={{"content",Json::array({{{"type","text"},{"text",data.dump()}}})},{"isError",false}};}catch(const std::exception&e){result={{"content",Json::array({{{"type","text"},{"text",e.what()}}})},{"isError",true}};}
   }else{emit(error(id,-32601,"Method not found"));continue;}
   emit({{"jsonrpc","2.0"},{"id",id},{"result",result}});
  }catch(const std::exception&e){emit(error(id,-32602,e.what()));}
 }
}
}
int main(int argc,char**argv){
 signal(SIGPIPE,SIG_IGN);
 try{
  std::string root,assets,encoder,shot;int i=1;
  while(i<argc&&std::string(argv[i]).starts_with("--")){std::string flag=argv[i++];if(flag=="--help"){std::cout<<"studio-headless --root DIR --assets DIR --encoder FFMPEG [--shot FILE] cli TOOL [JSON]\nstudio-headless --root DIR --assets DIR --encoder FFMPEG batch|mcp\nBatch stdin: one {\"tool\":\"open\",\"arguments\":{\"path\":\"shot.json\"}} per line. All outputs are JSON lines.\n";return 0;}if(i>=argc)throw std::invalid_argument("Missing flag value");std::string value=argv[i++];if(flag=="--root")root=value;else if(flag=="--assets")assets=value;else if(flag=="--encoder")encoder=value;else if(flag=="--shot")shot=value;else throw std::invalid_argument("Unknown flag: "+flag);}
  if(root.empty()||assets.empty()||encoder.empty()||i>=argc)throw std::invalid_argument("Required: --root, --assets, --encoder and cli|batch|mcp (see --help)");
  Service s(Host(root,assets,encoder));if(!shot.empty())s.call("open",{{"path",shot}});std::string mode=argv[i++];
  if(mode=="mcp"){if(i!=argc)throw std::invalid_argument("Unexpected MCP arguments");mcp(s);return 0;}
  if(mode=="cli"){if(i>=argc)throw std::invalid_argument("Missing tool");std::string name=argv[i++];Json a=i<argc?Json::parse(argv[i++]):Json::object();if(i!=argc)throw std::invalid_argument("Unexpected arguments");emit({{"ok",true},{"result",s.call(name,a)}});return 0;}
  if(mode=="batch"){if(i!=argc)throw std::invalid_argument("Unexpected batch arguments");bool failed=false;std::string text;while(line(text)){try{auto q=Json::parse(text);emit({{"ok",true},{"result",s.call(q.at("tool"),q.value("arguments",Json::object()))}});}catch(const std::exception&e){failed=true;emit({{"ok",false},{"error",{{"code","operation_failed"},{"message",e.what()}}}});}}return failed?1:0;}
  throw std::invalid_argument("Unknown interface");
 }catch(const std::exception&e){emit({{"ok",false},{"error",{{"code","operation_failed"},{"message",e.what()}}}});return 1;}
}

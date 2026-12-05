#include "document.hpp"
namespace studio {
void build_lamp_action(Document&,int,int,int);
bool Document::camera_command(const Json &cmd){
  std::string op=cmd.at("op");
  if(op=="lampAction"){build_lamp_action(*this,cmd.value("approach",100),cmd.value("apex",142),cmd.value("landing",166));return true;}
  if(op=="createCamera"){
    ShotCamera c;c.name=cmd.value("name",std::string("Camera ")+std::to_string(cameras.size()+1));
    CameraPose p=cmd.value("pose",CameraPose{0,2,14,0,0,0,35});validate_camera_pose(p);
    for(int i=0;i<7;i++)c.channels[i].value=p[i];cameras.push_back(c);
    cameras=load_cameras(save_cameras(cameras),end);return true;
  }
  if(op=="renderCamera"){int id=cmd.at("camera");if(id< -1||id>=int(cameras.size()))throw std::runtime_error("Invalid render camera");render_camera=id;return true;}
  if(op!="cameraValue"&&op!="cameraKey")return false;
  int id=cmd.at("camera");if(id<0||id>=int(cameras.size()))throw std::runtime_error("Invalid camera");
  auto &c=cameras[id];
  if(op=="cameraValue"){
    int ch=cmd.at("channel");if(ch<0||ch>=7)throw std::runtime_error("Invalid camera channel");float v=cmd.at("value");auto p=camera_pose(c,frame);p[ch]=v;validate_camera_pose(p);
    // Editing an animated channel updates its key at this frame; unkeyed channels remain static.
    if(c.channels[ch].keys.empty())c.channels[ch].value=v;
    else upsert(c.channels[ch],int(std::round(frame)),v,"smooth",true);
  }else{
    auto p=camera_pose(c,frame);for(int i=0;i<7;i++)upsert(c.channels[i],int(std::round(frame)),p[i],"smooth",true);
  }return true;
}
}

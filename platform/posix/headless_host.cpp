#include "../../native/headless/service.hpp"
#include <fstream>
#include <unistd.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <cerrno>
#include <cstring>
#include <signal.h>
extern char **environ;
namespace studio::headless {
namespace {
struct Output {
 int dir=-1,fd=-1;std::string temporary,name;
 explicit Output(const fs::path&p){
  name=p.filename();dir=::open(p.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
  if(dir<0)throw std::runtime_error("Cannot open output directory");
  for(int i=0;i<100;i++){temporary=".studio-"+std::to_string(getpid())+"-"+std::to_string(arc4random());fd=openat(dir,temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);if(fd>=0)break;}
  if(fd<0){close(dir);throw std::runtime_error("Cannot reserve output");}
 }
 void commit(){if(fsync(fd)||linkat(dir,temporary.c_str(),dir,name.c_str(),0))throw std::runtime_error("Cannot publish output (existing outputs are protected)");fsync(dir);}
 ~Output(){if(fd>=0)close(fd);if(dir>=0){unlinkat(dir,temporary.c_str(),0);close(dir);}}
};
void write_all(int fd,const void*p,size_t count){auto b=static_cast<const char*>(p);while(count){ssize_t n=write(fd,b,count);if(n<0&&errno==EINTR)continue;if(n<=0)throw std::runtime_error("Output write failed");b+=n;count-=n;}}
}
Host::Host(fs::path r,fs::path a,fs::path e):root(fs::canonical(r)),assets(fs::canonical(a)),encoder(fs::canonical(e)){
 if(!fs::is_directory(root)||!fs::is_directory(assets)||access(encoder.c_str(),X_OK))throw std::runtime_error("Invalid host configuration");
}
fs::path Host::path(const std::string&s,bool output)const{
 if(s.empty())throw std::runtime_error("Empty path");fs::path p=s;if(p.is_relative())p=root/p;
 p=output?fs::canonical(p.parent_path())/p.filename():fs::canonical(p);
 auto rel=p.lexically_relative(root);if(rel.empty()||rel=="."||*rel.begin()=="..")throw std::runtime_error("Path outside trust root");
 if(output&&(p.filename()=="."||p.filename()==".."||fs::symlink_status(p).type()!=fs::file_type::not_found))throw std::runtime_error("Output already exists or is unsafe");
 return p;
}
Json Host::read(const std::string&s)const{auto p=path(s);if(!fs::is_regular_file(p)||fs::file_size(p)>32*1024*1024)throw std::runtime_error("Shot must be a regular file under 32 MiB");std::ifstream f(p);Json j;f>>j;return j;}
void Host::save(const std::string&s,const Json&j)const{Output o(path(s,true));auto text=j.dump(2)+"\n";write_all(o.fd,text.data(),text.size());o.commit();}
void Host::encode(const std::string&s,int w,int h,int fps,int count,const std::function<RayImage(int)>&frame,bool png)const{
 if(!png&&(w%2||h%2))throw std::runtime_error("MOV dimensions must be even");Output out(path(s,true));
 int input[2];if(pipe(input))throw std::runtime_error("Cannot create encoder pipe");
 std::vector<std::string> args={encoder.string(),"-hide_banner","-loglevel","error","-f","rawvideo","-pixel_format","rgba","-video_size",std::to_string(w)+"x"+std::to_string(h),"-framerate",std::to_string(fps),"-i","pipe:0","-an","-frames:v",std::to_string(count)};
 if(png)args.insert(args.end(),{"-c:v","png","-f","image2pipe"});
 else args.insert(args.end(),{"-c:v","libx264","-preset","fast","-crf","17","-pix_fmt","yuv420p","-movflags","frag_keyframe+empty_moov","-f","mov"});
 args.push_back("pipe:1");std::vector<char*> argv;for(auto&a:args)argv.push_back(a.data());argv.push_back(nullptr);
 posix_spawn_file_actions_t actions;posix_spawn_file_actions_init(&actions);posix_spawn_file_actions_adddup2(&actions,input[0],0);posix_spawn_file_actions_adddup2(&actions,out.fd,1);posix_spawn_file_actions_addclose(&actions,input[1]);posix_spawn_file_actions_addclose(&actions,input[0]);
 pid_t pid;int error=posix_spawn(&pid,encoder.c_str(),&actions,nullptr,argv.data(),environ);posix_spawn_file_actions_destroy(&actions);close(input[0]);
 if(error){close(input[1]);throw std::runtime_error("Cannot spawn encoder");}
 try{for(int i=0;i<count;i++){auto image=frame(i);write_all(input[1],image.rgba.data(),image.rgba.size());}}catch(...){close(input[1]);kill(pid,SIGTERM);int status;while(waitpid(pid,&status,0)<0&&errno==EINTR){}throw;}
 close(input[1]);int status=0;while(waitpid(pid,&status,0)<0){if(errno!=EINTR)throw std::runtime_error("Cannot wait for encoder");}if(!WIFEXITED(status)||WEXITSTATUS(status))throw std::runtime_error("Encoder failed");out.commit();
}
}

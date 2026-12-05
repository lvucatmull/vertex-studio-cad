#import <Metal/Metal.h>
#import <Foundation/Foundation.h>
#include <fstream>
#include <iostream>
#include <cassert>
static id<MTLDevice> metal_device;
#include "../../platform/macos/raytrace.hpp"
int main(int argc,char**argv){@autoreleasepool{
 assert(argc==2);metal_device=MTLCreateSystemDefaultDevice();assert(metal_device);
 std::ifstream input(argv[1]);studio::Json cases;input>>cases;studio::Json results=studio::Json::array();
 for(auto &c:cases){
  studio::RayPacket p{c["faces"].get<std::vector<float>>(),c["nodes"].get<std::vector<float>>(),c["parameters"].get<std::vector<float>>(),c["lights"].get<std::vector<float>>(),c["texture"].get<std::vector<unsigned>>()};
  studio::RayOptions o{96,54,int(p.parameters[18]),int(p.parameters[19]),bool(p.parameters[27])};auto image=metal_raytrace(p,o);auto cpu=c["rgba"].get<std::vector<unsigned char>>();
  double sum=0;int maximum=0,large=0;for(size_t i=0;i<cpu.size();i++){if(i%4==3)continue;int d=std::abs(int(cpu[i])-image.rgba[i]);sum+=d;maximum=std::max(maximum,d);large+=d>10;}
  double mae=sum/(96*54*3);results.push_back({{"device",std::string(metal_device.name.UTF8String)},{"completedMetalReadback",true},{"variant",c["variant"]},{"mae",mae},{"max",maximum},{"large",large}});assert(mae<.1&&large<30);
  if(c["variant"]==8){auto saved=metal_device;metal_device=nil;bool rejected=false;try{metal_raytrace(p,o);}catch(const std::exception&){rejected=true;}metal_device=saved;assert(rejected);}
 }
 std::cout<<results.dump(2)<<"\n";
}}

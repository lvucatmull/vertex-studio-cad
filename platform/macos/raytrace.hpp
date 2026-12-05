// Metal platform adapter: the generated Core shader owns all image synthesis.
#include "../../native/core/raytrace.hpp"
#include <chrono>
static id<MTLComputePipelineState> ray_pipeline;
static id<MTLCommandQueue> ray_queue;
static double ray_initialization_ms=0;
static studio::RayImage metal_raytrace(const studio::RayPacket &p,const studio::RayOptions &o){
 auto start=std::chrono::steady_clock::now();
 if(!ray_pipeline){
  NSError *error=nil;
  NSString *path=[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"raytrace.metal"];
  NSString *source=[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:&error];
  if(!source)throw std::runtime_error(error.localizedDescription.UTF8String);
  id<MTLLibrary> library=[metal_device newLibraryWithSource:source options:nil error:&error];
  if(!library)throw std::runtime_error(error.localizedDescription.UTF8String);
  ray_pipeline=[metal_device newComputePipelineStateWithFunction:[library newFunctionWithName:@"ray_main"] error:&error];
  if(!ray_pipeline)throw std::runtime_error(error.localizedDescription.UTF8String);
  ray_queue=[metal_device newCommandQueue];
  ray_initialization_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 }
 auto upload=[](const auto &data){auto size=std::max(size_t(16),data.size()*sizeof(data[0]));id<MTLBuffer> b=[metal_device newBufferWithLength:size options:MTLResourceStorageModeShared];if(!b)throw std::runtime_error("Metal allocation failed");if(!data.empty())memcpy(b.contents,data.data(),data.size()*sizeof(data[0]));return b;};
 NSArray<id<MTLBuffer>> *buffers=@[upload(p.faces),upload(p.nodes),upload(p.parameters),upload(p.lights),upload(p.texture)];
 studio::RayImage image{o.width,o.height,std::vector<unsigned char>(size_t(o.width)*o.height*4),0};
 id<MTLBuffer> output=[metal_device newBufferWithLength:image.rgba.size() options:MTLResourceStorageModeShared];
 auto command=[ray_queue commandBuffer];auto encoder=[command computeCommandEncoder];[encoder setComputePipelineState:ray_pipeline];
 for(unsigned i=0;i<5;i++)[encoder setBuffer:buffers[i] offset:0 atIndex:i];[encoder setBuffer:output offset:0 atIndex:5];
 [encoder dispatchThreads:MTLSizeMake(o.width,o.height,1) threadsPerThreadgroup:MTLSizeMake(8,8,1)];[encoder endEncoding];[command commit];[command waitUntilCompleted];
 if(command.status!=MTLCommandBufferStatusCompleted)throw std::runtime_error(command.error.localizedDescription.UTF8String);
 memcpy(image.rgba.data(),output.contents,image.rgba.size());
 image.milliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return image;
}

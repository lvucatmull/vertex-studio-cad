// Platform adapter only: upload, dispatch, completion and readback. No image synthesis.
window.studioComputeRay = async (packetSource, output) => {
 const start=performance.now();
 if(!window.studioRayDevice){
  const init=performance.now();
  const adapter=await navigator.gpu?.requestAdapter({powerPreference:'high-performance'});
  if(!adapter)throw Error('No WebGPU compute adapter; choose CPU explicitly');
  const device=await adapter.requestDevice();
  const info=adapter.info;
  const module=device.createShaderModule({code:await(await fetch('raytrace.wgsl')).text()});
  const diagnostics=await module.getCompilationInfo();
  if(diagnostics.messages.some(m=>m.type==='error'))throw Error(diagnostics.messages.map(m=>m.message).join('\n'));
  const pipeline=await device.createComputePipelineAsync({layout:'auto',compute:{module,entryPoint:'main'}});
  window.studioRayDevice={device,pipeline};
  window.studioRaySystem={adapter:{vendor:info.vendor,architecture:info.architecture,device:info.device,description:info.description,isFallbackAdapter:adapter.isFallbackAdapter??info.isFallbackAdapter??null},features:[...adapter.features],timestampMode:'synchronized wall time (queue completion + mapAsync), no timestamp-query instrumentation',initializationMs:performance.now()-init};
  device.lost.then(info=>{window.studioRayDevice=null;window.studioRayFailure=info.message;});
 }
 const {device,pipeline}=window.studioRayDevice;
 const packet=typeof packetSource==='function'?packetSource():packetSource;
 device.pushErrorScope('validation');
 const buffers=packet.map(bytes=>{const buffer=device.createBuffer({size:Math.max(16,bytes.byteLength),usage:GPUBufferUsage.STORAGE|GPUBufferUsage.COPY_DST});if(bytes.byteLength)device.queue.writeBuffer(buffer,0,bytes);return buffer;});
 const size=output.byteLength;
 const target=device.createBuffer({size,usage:GPUBufferUsage.STORAGE|GPUBufferUsage.COPY_SRC});
 const read=device.createBuffer({size,usage:GPUBufferUsage.MAP_READ|GPUBufferUsage.COPY_DST});
 try{
  const bind=device.createBindGroup({layout:pipeline.getBindGroupLayout(0),entries:[...buffers,target].map((buffer,binding)=>({binding,resource:{buffer}}))});
  const encoder=device.createCommandEncoder();const pass=encoder.beginComputePass();pass.setPipeline(pipeline);pass.setBindGroup(0,bind);pass.dispatchWorkgroups(Math.ceil(packet[2][16]/8),Math.ceil(packet[2][17]/8));pass.end();encoder.copyBufferToBuffer(target,0,read,0,size);
  device.queue.submit([encoder.finish()]);await device.queue.onSubmittedWorkDone();
  const error=await device.popErrorScope();if(error)throw Error(error.message);
  await read.mapAsync(GPUMapMode.READ);output.set(new Uint8Array(read.getMappedRange()));read.unmap();
  return performance.now()-start;
 }finally{for(const buffer of [...buffers,target,read])buffer.destroy();}
};

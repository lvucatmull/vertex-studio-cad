// One authored time -> one completed GPU scene render -> one encoded packet.
// The scene canvas is a separate WebGPU target, never a crop of the editor.
window.studioExport = () => {
  if (window.studioExportBusy) return;
  window.studioExportBusy = true;
  // File > Export is invoked from inside a WASM ImGui draw. Finish that draw first.
  setTimeout(async () => {
    let encoder,started=false;const wallStart=performance.now();
    const chunks=[],trace=[];
    const call=(name,types=[],values=[])=>JSON.parse(Module.ccall(name,'string',types,values));
    try {
      if(typeof VideoEncoder==='undefined')throw Error('This browser needs WebCodecs VideoEncoder for frame-exact export');
      let canvas=document.getElementById('export-canvas');
      if(!canvas){canvas=document.createElement('canvas');canvas.id='export-canvas';canvas.hidden=true;document.body.append(canvas);}
      const initial=JSON.parse(Module.ccall('studio_state','string',[],[]));
      const height=initial.rendering?.outputHeight||720,width=height*16/9;canvas.width=width;canvas.height=height;
      const config={codec:'vp09.00.10.08',width,height,framerate:initial.fps,bitrate:6000000,latencyMode:'quality',hardwareAcceleration:'prefer-software'};
      if(!(await VideoEncoder.isConfigSupported(config)).supported)throw Error('VP9 frame-exact encoding is not supported in this browser');
      let encodingError;
      encoder=new VideoEncoder({output:chunk=>{const data=new Uint8Array(chunk.byteLength);chunk.copyTo(data);chunks.push({timestamp:chunk.timestamp,key:chunk.type==='key',data});},error:error=>{encodingError=error;}});
      encoder.configure(config);
      let info=call('studio_export_begin',['number','number'],[width,height]);
      if(info.error)throw Error(info.error);started=true;
      while(!info.complete){
        const source=info.frame;const renderStart=performance.now();
        await new Promise((resolve,reject)=>{
          window.studioExportFrameResolve=resolve;window.studioExportFrameReject=reject;
          Promise.resolve(Module.ccall('studio_export_render','number',['number'],[source],{async:true})).then(ok=>{if(!ok)reject(Error(call('studio_export_info').error||'Scene render failed'));},reject);
        });
        const renderMs=performance.now()-renderStart;
        if(window.studioExportFrameObserver)await window.studioExportFrameObserver(canvas,source);
        const encodeStart=performance.now();
        // A test can deliberately make rendering slower than the authored FPS.
        if(window.studioExportTestDelayMs)await new Promise(r=>setTimeout(r,window.studioExportTestDelayMs));
        const frame=new VideoFrame(canvas,{timestamp:info.timestampUs,duration:info.durationUs});
        encoder.encode(frame,{keyFrame:source===1||(source-1)%(initial.fps*2)===0});frame.close();
        await encoder.flush();if(encodingError)throw encodingError;
        if(chunks.length!==source)throw Error('Encoder did not return exactly one packet per rendered frame');
        const rendered=call('studio_export_info');
        trace.push({renderMs,encodeMs:performance.now()-encodeStart,rayMs:JSON.parse(Module.ccall("studio_state","string",[],[])).rayMs,rayBackend:initial.rendering?.rayBackend||"CPU",sourceFrame:source,timestampUs:info.timestampUs,durationUs:info.durationUs,gpuComplete:rendered.gpuComplete,renderEngine:initial.rendering?.engine||'Preview',meshProbe:rendered.meshProbe,framing:rendered.framing});
        info=call('studio_export_accept',['number'],[source]);if(info.error)throw Error(info.error);
        window.studioExportProgress={frame:source,total:info.total};
      }
      encoder.close();encoder=null;
      const bytes=studioWebM({width,height,fps:initial.fps,frames:chunks});
      window.studioExportResult={wallMs:performance.now()-wallStart,raySystem:window.studioRaySystem,rayBackend:initial.rendering?.rayBackend||"CPU",completed:true,frames:chunks.length,fps:initial.fps,width,height,durationUs:Math.round(chunks.length*1e6/initial.fps),trace};
      studioDownload(new Blob([bytes],{type:'video/webm'}),'shot.webm');
    } catch(error) {
      window.studioExportResult={completed:false,error:error.message+(window.studioRayFailure?': '+window.studioRayFailure:''),frames:chunks.length,trace};
      console.error('Animation export:',error);
    } finally {
      if(encoder?.state!=='closed')encoder?.close();
      if(started)call('studio_export_end');
      window.studioExportFrameResolve=window.studioExportFrameReject=null;
      window.studioExportBusy=false;
    }
  },0);
};

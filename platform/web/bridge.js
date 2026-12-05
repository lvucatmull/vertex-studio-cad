function studioDownload(blob,name){const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000);}
      window.studioSave=text=>studioDownload(new Blob([text],{type:'application/json'}),'shot.animation.json');
      function studioLoad(text){const result=JSON.parse(Module.ccall('studio_command','string',['string'],[JSON.stringify({op:'load',data:JSON.parse(text)})]));if(result.error)throw Error(result.error);}
      window.studioOpen=()=>{const input=document.getElementById('project-file');input.click();};
      window.studioRestore=()=>{const text=localStorage.getItem('studio-imgui-recovery');if(text)studioLoad(text);};
      window.studioExport=async()=>{
        const original=JSON.parse(Module.ccall('studio_state','string',[],[])),seek=frame=>Module.ccall('studio_command','string',['string'],[JSON.stringify({op:'seek',frame})]);
        let stream;try{seek(1);await new Promise(r=>setTimeout(r,100));stream=Module.canvas.captureStream(original.fps);const mime=['video/webm;codecs=vp9','video/webm'].find(x=>MediaRecorder.isTypeSupported(x)),r=new MediaRecorder(stream,{mimeType:mime}),chunks=[];r.ondataavailable=e=>{if(e.data.size)chunks.push(e.data);};const done=new Promise(resolve=>r.onstop=resolve);r.start(100);const start=performance.now();await new Promise(resolve=>{const tick=now=>{seek(Math.min(original.end,1+(now-start)*original.fps/1000));if(now-start>=original.end/original.fps*1000)resolve();else requestAnimationFrame(tick);};requestAnimationFrame(tick);});r.stop();await done;studioDownload(new Blob(chunks,{type:mime}),'shot.webm');}finally{stream?.getTracks().forEach(t=>t.stop());seek(original.frame);}
      };
      var Module = {
        canvas: document.getElementById("canvas"),
        onRuntimeInitialized: function () {
          document.getElementById("loading").textContent = "INITIALIZING WEBGPU DEVICE…";
        },
        onAbort: function (reason) {
          document.getElementById("loading").textContent = "WEBGPU RUNTIME FAILED — " + reason;
          document.getElementById("runtime-status").textContent = "WebGPU runtime initialization failed.";
          parent.postMessage({type:"studio-error",message:"WebGPU runtime failed: "+reason},location.origin);
        },
        onExit: function (code) {
          if(code) parent.postMessage({type:"studio-error",message:"Native runtime exited: "+code},location.origin);
        }
      };
      if (!("gpu" in navigator)) {
        document.getElementById("loading").textContent = "WEBGPU SUPPORT IS REQUIRED";
        document.getElementById("runtime-status").textContent = "This CAD runtime requires a browser with WebGPU support.";
        parent.postMessage({type:"studio-error",message:"A WebGPU-enabled desktop browser is required"},location.origin);
      }

window.studioImportTexture=()=>{
 const input=document.createElement("input");input.type="file";input.accept="image/png";input.id="texture-file";document.getElementById("texture-file")?.remove();document.body.append(input);
 input.onchange=async()=>{try{
  const file=input.files[0];if(!file)return;if(file.size>8*1024*1024)throw Error("PNG is larger than 8 MB");
  const bytes=new Uint8Array(await file.arrayBuffer());if([137,80,78,71,13,10,26,10].some((v,i)=>bytes[i]!==v))throw Error("Choose a valid PNG image");
  const image=await createImageBitmap(file);if(image.width>512||image.height>512){image.close();throw Error("PNG maximum size is 512 x 512");}
  const canvas=document.createElement("canvas");canvas.width=image.width;canvas.height=image.height;const ctx=canvas.getContext("2d");ctx.drawImage(image,0,0);image.close();
  const pixels=Array.from(ctx.getImageData(0,0,canvas.width,canvas.height).data,v=>v.toString(16).padStart(2,"0")).join("");
  const result=JSON.parse(Module.ccall("studio_command","string",["string"],[JSON.stringify({op:"renderSettings",settings:{texture:"custom",mode:"Textured",width:canvas.width,height:canvas.height,pixels}})]));if(result.error)throw Error(result.error);
 }catch(e){Module.ccall("studio_command","string",["string"],[JSON.stringify({op:"textureError",message:e.message})]);}};
 input.click();
};

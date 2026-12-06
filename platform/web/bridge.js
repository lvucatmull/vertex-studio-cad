function studioDownload(blob,name){const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000);}
      window.studioSave=text=>studioDownload(new Blob([text],{type:'application/json'}),'shot.animation.json');
      function studioLoad(text){const result=studioInvokeCommand(Module,{op:'load',data:JSON.parse(text)});if(result.error)throw Error(result.error);}
      window.studioOpen=()=>{const input=document.getElementById('project-file');input.click();};
      window.studioRestore=()=>{const text=localStorage.getItem('studio-imgui-recovery');if(text)studioLoad(text);};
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
  const result=studioInvokeCommand(Module,{op:"renderSettings",settings:{texture:"custom",mode:"Textured",width:canvas.width,height:canvas.height,pixels}});if(result.error)throw Error(result.error);
 }catch(e){studioInvokeCommand(Module,{op:"textureError",message:e.message});}};
 input.click();
};

window.studioImportModel=()=>{
 document.getElementById("model-file")?.remove();
 const input=document.createElement("input");input.type="file";input.accept=".glb";input.id="model-file";input.hidden=true;document.body.append(input);
 const error=message=>{document.getElementById("runtime-status").textContent=message;return studioInvokeCommand(Module,{op:"importError",message});};
 input.oncancel=()=>error("Import canceled");
 input.onchange=async()=>{let pointer=0;try{
  const file=input.files[0];if(!file){error("Import canceled");return;}
  if(!file.name.toLowerCase().endsWith(".glb")||file.size>8*1024*1024)throw Error("Choose a GLB file up to 8 MB");
  const bytes=new Uint8Array(await file.arrayBuffer());pointer=Module._malloc(bytes.length);if(!pointer)throw Error("Cannot allocate import buffer");Module.HEAPU8.set(bytes,pointer);
  const result=JSON.parse(Module.ccall("studio_import_glb","string",["number","number","string"],[pointer,bytes.length,file.name]));
  document.getElementById("runtime-status").textContent=result.error||result.status||"Imported static GLB";
 }catch(e){error(e.message);}finally{if(pointer)Module._free(pointer);input.value="";}};
 input.click();
};

window.studioDownloadGlb=(pointer,size)=>{try{studioDownload(new Blob([Module.HEAPU8.slice(pointer,pointer+size)],{type:"model/gltf-binary"}),"shot.glb");window.studioGlbResult={completed:true,bytes:size};return 1;}catch(e){window.studioGlbResult={completed:false,error:e.message};return 0;}};

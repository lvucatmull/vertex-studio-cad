import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const read=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>el.contentWindow.studioInvokeCommand(el.contentWindow.Module,c),c);
async function click(p,name){const s=await read(p),r=s.widgets[name],b=await p.locator('iframe').boundingBox();expect(r,name).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);await p.waitForTimeout(100);}
async function choose(p,file){await click(p,'Menu File');const chooser=p.waitForEvent('filechooser');await click(p,'Menu Import...');await(await chooser).setFiles(file);}
test('GLB Import adds an embedded model, preserves shot, transforms, undo/reload and renders',async({page})=>{
 test.setTimeout(180000);
 await page.goto('/');await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
 await page.frameLocator('iframe').locator('#project-file').setInputFiles('/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json');
 await fs.mkdir('/private/tmp/studio-import-source',{recursive:true});await fs.copyFile('tests/fixtures/import/import-cube.glb','/private/tmp/studio-import-source/import-cube.glb');
 const before=await read(page);await choose(page,'/private/tmp/studio-import-source/import-cube.glb');await expect.poll(async()=>{const s=await read(page);if(s.error)throw Error(s.error);return s.imports?.length;}).toBe(1);
 const imported=await read(page),joint=imported.joints.length-1;expect(imported.joints.slice(0,-1)).toEqual(before.joints);for(const k of ['frame','end','fps','cameras','renderCamera','playbackRange'])expect(imported[k]).toEqual(before[k]);expect(imported.meshProbe.length).toBe(before.meshProbe.length+1);
 await click(page,'import-cube');expect((await read(page)).selected).toBe(joint);
 await click(page,'Translate X');await page.keyboard.press('Control+A');await page.keyboard.type('1.25');await page.keyboard.press('Enter');
 await click(page,'Select Translate X');await click(page,'Key selected channels');expect((await read(page)).joints[joint].channels[0].keys[0].value).toBeCloseTo(1.25,3);expect((await read(page)).joints.slice(0,-1)).toEqual(before.joints);
 await fs.mkdir('/private/tmp/studio-import-web',{recursive:true});await page.screenshot({path:'/private/tmp/studio-import-web/imported.png'});
 const download=page.waitForEvent('download');await click(page,'Save project');const saved=await download;await saved.saveAs('/private/tmp/studio-import-web/embedded.animation.json');
 const json=JSON.parse(await fs.readFile('/private/tmp/studio-import-web/embedded.animation.json'));expect(json.imports[0].positions).toHaveLength(108);
 await fs.rename('/private/tmp/studio-import-source/import-cube.glb','/private/tmp/studio-import-source/relocated.glb');
 await choose(page,'tests/fixtures/import/import-cube.glb');await expect.poll(async()=>(await read(page)).imports.length).toBe(2);expect((await read(page)).imports[1].name).toBe('import-cube_2');await click(page,'Undo');expect((await read(page)).imports.length).toBe(1);await click(page,'Redo');expect((await read(page)).imports.length).toBe(2);
 for(const file of ['broken.glb','unsupported-skin.glb']){const stable=(await read(page)).imports;await choose(page,'tests/fixtures/import/'+file);await expect.poll(async()=>(await read(page)).error).toBeTruthy();expect((await read(page)).imports).toEqual(stable);}
 await page.frameLocator('iframe').locator('#model-file').evaluate(el=>el.dispatchEvent(new Event('cancel')));await expect.poll(async()=>(await read(page)).status).toContain('Import canceled');
 await page.frameLocator('iframe').locator('#project-file').setInputFiles('/private/tmp/studio-import-web/embedded.animation.json');await expect.poll(async()=>(await read(page)).imports.length).toBe(1);
 // Render the saved imported shot into the distinct scene-only GPU target.
 await page.locator('iframe').evaluate(el=>{const w=el.contentWindow;w.studioInvokeCommand(w.Module,{op:'renderSettings',settings:{engine:'Preview',outputHeight:720}});w.studioDownload=()=>{};w.studioExportFrameObserver=async(canvas)=>{const bitmap=await createImageBitmap(canvas),c=w.document.createElement('canvas');c.width=canvas.width;c.height=canvas.height;const ctx=c.getContext('2d');ctx.drawImage(bitmap,0,0);bitmap.close();const data=ctx.getImageData(0,0,c.width,c.height).data;let red=0;for(let i=0;i<data.length;i+=4)if(data[i]>50&&data[i]>data[i+1]*2&&data[i]>data[i+2]*2)red++;w.importRenderedRed=red;};w.studioExport();});
 await expect.poll(async()=>page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult?.completed),{timeout:90000}).toBe(true);
 const red=await page.locator('iframe').evaluate(el=>el.contentWindow.importRenderedRed);expect(red).toBeGreaterThan(100);
 const rendered=await page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult);expect(rendered.frames).toBe(before.end);
 await fs.writeFile('/private/tmp/studio-import-web/render-proof.json',JSON.stringify({renderedRedPixels:red,savedImports:json.imports.length,frames:rendered.frames,fps:rendered.fps,gpuCompleted:rendered.trace.every(f=>f.gpuComplete)},null,2));
});

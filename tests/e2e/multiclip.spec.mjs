import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const read=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
const cmd=(p,c)=>p.locator('iframe').evaluate((el,c)=>el.contentWindow.studioInvokeCommand(el.contentWindow.Module,c),c);
async function click(p,name){const s=await read(p),r=s.widgets[name],b=await p.locator('iframe').boundingBox();expect(r,name).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);await p.waitForTimeout(180);}
async function choose(p,file){await click(p,'Menu File');const chooser=p.waitForEvent('filechooser');await click(p,'Menu Import...');await(await chooser).setFiles(file);await p.waitForTimeout(300);}
test('multiclip selection, cancel, draft protection, edit and embedded roundtrip',async({page})=>{
 test.setTimeout(180000);await fs.mkdir('deliverables/multiclip/web',{recursive:true});await page.goto('/');await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
 await page.frameLocator('iframe').locator('#project-file').setInputFiles('/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json');
 const before=await read(page),root=before.joints.length;
 await choose(page,'tests/fixtures/import/weighted-duplicate-clips.glb');let s=await read(page);expect(s.importClips.map(c=>c.name)).toEqual(['Reach','Reach','']);expect(s.joints).toEqual(before.joints);await click(page,'Cancel clip import');expect((await read(page)).joints).toEqual(before.joints);
 await choose(page,'tests/fixtures/import/weighted-multiclip.glb');s=await read(page);expect(s.importClips).toEqual([{index:0,name:'Reach',duration:1},{index:1,name:'Turn',duration:2}]);
 await page.screenshot({path:'deliverables/multiclip/web/selection.png'});await click(page,'Import clip 1');await click(page,'Import selected clip');s=await read(page);expect(s.imports.at(-1).sourceClip).toBe('Turn');expect(s.imports.at(-1).animationEnd).toBe(49);expect(s.joints.slice(0,root)).toEqual(before.joints);
 for(const key of ['end','fps','cameras','playbackRange'])expect(s[key]).toEqual(before[key]);
 await cmd(page,{op:'seek',frame:49});await cmd(page,{op:'value',joint:root+3,channel:0,frame:49,value:.25});
 let dl=page.waitForEvent('download');await click(page,'Save project');await(await dl).saveAs('deliverables/multiclip/web/turn-edited.animation.json');
 await page.frameLocator('iframe').locator('#project-file').setInputFiles('deliverables/multiclip/web/turn-edited.animation.json');await expect.poll(async()=>(await read(page)).imports.at(-1).sourceClip).toBe('Turn');
 expect((await read(page)).joints[root+3].channels[0].keys.at(-1).value).toBe(.25);
 dl=page.waitForEvent('download');await click(page,'Menu File');await click(page,'Menu Export Scene');await click(page,'Menu GLB...');await(await dl).saveAs('deliverables/multiclip/web/turn-edited.glb');
 await cmd(page,{op:'poseValue',joint:root+3,channel:1,value:.3});const draft=await read(page);await choose(page,'tests/fixtures/import/weighted-multiclip.glb');s=await read(page);expect(s.draftCount).toBe(draft.draftCount);expect(s.joints).toEqual(draft.joints);expect(s.importClips).toEqual([]);
 await fs.writeFile('deliverables/multiclip/web/proof.json',JSON.stringify({selected:'Turn',seconds:2,cancel:true,duplicateAndEmptyNames:true,draftProtected:true,existingShotPreserved:true,editSaveReopenExport:true},null,2));
});
test('failed selected clip leaves shot untouched and permits shorter clip retry',async({page})=>{
 await page.goto('/');await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
 await cmd(page,{op:'shot',name:'Short import target',end:25});const before=await read(page);
 await choose(page,'tests/fixtures/import/weighted-multiclip.glb');await click(page,'Import clip 1');await click(page,'Import selected clip');let s=await read(page);
 expect(s.status).toContain('exceeds shot length');expect(s.joints).toEqual(before.joints);expect(s.imports).toEqual(before.imports);expect(s.importClips.length).toBe(2);
 await click(page,'Import clip 0');await click(page,'Import selected clip');s=await read(page);expect(s.imports.at(-1).sourceClip).toBe('Reach');expect(s.end).toBe(25);
});

import {test,expect} from "@playwright/test";
import fs from "node:fs/promises";
const read=p=>p.locator("iframe").evaluate(el=>JSON.parse(el.contentWindow.Module.ccall("studio_state","string",[],[])));
const cmd=(p,c)=>p.locator("iframe").evaluate((el,c)=>el.contentWindow.studioInvokeCommand(el.contentWindow.Module,c),c);
async function click(p,name){const s=await read(p),r=s.widgets[name],b=await p.locator("iframe").boundingBox();expect(r,name).toBeTruthy();await p.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);await p.waitForTimeout(120);}
test("external weighted character: import, review, edit, save, reopen, re-export",async({page})=>{
 test.setTimeout(180000);await fs.mkdir("deliverables/launch/web",{recursive:true});await page.goto("/");await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
 await page.frameLocator("iframe").locator("#project-file").setInputFiles("/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json");
 const before=await read(page),root=before.joints.length;await page.screenshot({path:"deliverables/launch/web/before.png"});
 await click(page,"Menu File");const chooser=page.waitForEvent("filechooser");await click(page,"Menu Import...");await(await chooser).setFiles("tests/fixtures/import/weighted-character.glb");
 await expect.poll(async()=>(await read(page)).imports?.length).toBe(1);const imported=await read(page);expect(imported.joints.slice(0,root)).toEqual(before.joints);expect(imported.joints.length).toBe(root+5);expect(imported.selected).toBe(root);for(const k of ["frame","end","fps","cameras","renderCamera","playbackRange"])expect(imported[k]).toEqual(before[k]);
 await cmd(page,{op:"seek",frame:25});await click(page,"Menu Animation");await click(page,"Menu Shot Review");await cmd(page,{op:"poseValue",joint:root+3,channel:1,value:.1});await click(page,"Mark current frame");expect((await read(page)).draftCount).toBe(1);await cmd(page,{op:"seek",frame:25});await click(page,"Pose ghosts");expect((await read(page)).poseGhosts).toBe(true);expect((await read(page)).reviewMarkers).toEqual([{frame:25,name:"Review"}]);
 await cmd(page,{op:"value",joint:root+3,channel:0,frame:25,value:.25});const edited=await read(page);expect(edited.joints[root+3].channels[0].keys.at(-1).value).toBe(.25);
 await page.screenshot({path:"deliverables/launch/web/after-review.png"});
 const download=page.waitForEvent("download");await click(page,"Save project");await(await download).saveAs("deliverables/launch/web/weighted.animation.json");const saved=JSON.parse(await fs.readFile("deliverables/launch/web/weighted.animation.json"));expect(saved.imports[0].rig.length).toBe(4);expect(saved.reviewMarkers.length).toBe(1);
 await cmd(page,{op:"undo"});await cmd(page,{op:"undo"});expect((await read(page)).reviewMarkers).toBeUndefined();await cmd(page,{op:"redo"});expect((await read(page)).reviewMarkers.length).toBe(1);
 await page.frameLocator("iframe").locator("#project-file").setInputFiles("deliverables/launch/web/weighted.animation.json");await expect.poll(async()=>(await read(page)).joints.length).toBe(root+5);expect((await read(page)).reviewMarkers.length).toBe(1);
 const glb=page.waitForEvent("download");await click(page,"Menu File");await click(page,"Menu Export Scene");await click(page,"Menu GLB...");await(await glb).saveAs("deliverables/launch/web/weighted.glb");expect((await fs.stat("deliverables/launch/web/weighted.glb")).size).toBeGreaterThan(1000);
 const after=await read(page);expect(after.joints.slice(0,root)).toEqual(before.joints);await fs.writeFile("deliverables/launch/web/proof.json",JSON.stringify({importedJoints:5,sourceFrames:25,reviewMarker:after.reviewMarkers,editedTranslation:after.joints[root+3].channels[0].keys.at(-1),existingShotPreserved:true,embeddedReopen:true,menuGLB:true},null,2));
});

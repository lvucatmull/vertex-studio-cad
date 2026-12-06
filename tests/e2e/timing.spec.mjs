import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const state=page=>page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(page,name,shift=false){const s=await state(page),r=s.widgets[name],b=await page.locator('iframe').boundingBox();expect(r,name).toBeTruthy();if(shift) await page.keyboard.down('Shift');await page.mouse.click(b.x+r[0]+r[2]/2,b.y+r[1]+r[3]/2);if(shift) await page.keyboard.up('Shift');await page.waitForTimeout(100);}
async function revealDope(page,name,top){
 const b=await page.locator('iframe').boundingBox();
 for(let i=0;i<15;i++) {const r=(await state(page)).widgets[name];if(r[1]>=top && r[1]<top+75)return;
  await page.mouse.move(b.x+800,b.y+top+40);await page.mouse.wheel(0,r[1]-top-35);await page.waitForTimeout(120);
 } throw Error('Could not reveal '+name);
}
test('Dope Sheet Spec: human cross-channel selection, group retime, cancel and one undo',async({page})=>{
 await page.goto('/');await expect.poll(async()=>{try{return (await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 await click(page, "Menu Examples"); await click(page, "Menu Wave example");
 await page.screenshot({path:'deliverables/timing-curves/dope-before.png'});
 const before=await state(page);await click(page,'Dope 0 0 1');await click(page,'Dope 0 1 1',true);
 const s=await state(page),r=s.widgets['Dope 0 0 1'],b=await page.locator('iframe').boundingBox();
 await page.mouse.move(b.x+r[0]+6,b.y+r[1]+6);await page.mouse.down();await page.mouse.move(b.x+r[0]+66,b.y+r[1]+6,{steps:8});await page.mouse.up();
 const moved=await state(page);expect(moved.joints[0].channels[0].keys[0].frame).toBeGreaterThan(1);expect(moved.joints[0].channels[1].keys[0].frame).toBe(moved.joints[0].channels[0].keys[0].frame);expect(moved.joints[0].channels[2]).toEqual(before.joints[0].channels[2]);
 await page.screenshot({path:'deliverables/timing-curves/dope-after.png'});
 await click(page,'Undo');expect((await state(page)).joints).toEqual(before.joints);
 // Escape during an actual preview restores both channels and the history length.
 await click(page,'Dope 0 0 1');
 const cancelBefore=await state(page),cr=cancelBefore.widgets['Dope 0 0 1'];
 await page.mouse.move(b.x+cr[0]+6,b.y+cr[1]+6);await page.mouse.down();await page.mouse.move(b.x+cr[0]+66,b.y+cr[1]+6,{steps:8});await page.keyboard.press('Escape');await page.mouse.up();await page.waitForTimeout(100);
 expect((await state(page)).joints).toEqual(before.joints);expect((await state(page)).undo).toBe(cancelBefore.undo);
 await page.screenshot({path:'deliverables/timing-curves/dope-sheet.png'});
});
test('native v2 human cubic roundtrip reopens in WASM with identical evaluated pose',async({page})=>{
 const path='tests/fixtures/timing/native/native-roundtrip.animation.json';
 test.skip(!await fs.stat(path).catch(()=>null),'Run the native roundtrip first');
 const native=JSON.parse(await fs.readFile('tests/fixtures/timing/native/native-open-state.json'));
 await page.goto('/');await expect.poll(async()=>{try{return (await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 await page.frameLocator('iframe').locator('#project-file').setInputFiles(path);
 await expect.poll(async()=>(await state(page)).joints).toEqual(native.joints);
 const reopened=await state(page);
 // Native SIMD/FMA and WASM may differ by a few single-precision ULPs.
 let maxDelta=0;
 reopened.evaluated.forEach((row,j)=>row.forEach((v,c)=>{maxDelta=Math.max(maxDelta,Math.abs(v-native.evaluated[j][c]));expect(v).toBeCloseTo(native.evaluated[j][c],4);}));
 await fs.writeFile('deliverables/timing-curves/cross-platform.json',JSON.stringify({jointsIdentical:true,frame:reopened.frame,maxEvaluatedDelta:maxDelta,nativeRoundtripVersion:2},null,2));
 await page.screenshot({path:'deliverables/timing-curves/native-to-web.png'});
});
test('Graph Spec: compare curves, actual in/out handle edit, undo/redo, play and v2 save/reopen',async({page})=>{
 await page.goto('/');await expect.poll(async()=>{try{return (await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 await click(page, "Menu Examples"); await click(page, "Menu Wave example");
 const top=(await state(page)).widgets['Dope 0 0 1'][1];
 await revealDope(page,'Dope 6 5 24',top);await click(page,'Dope 6 5 24');
 await revealDope(page,'Dope 7 5 24',top);await click(page,'Dope 7 5 24',true);
 {const s=await state(page),r=s.widgets['Dope 7 5 24'],b=await page.locator('iframe').boundingBox();await page.mouse.move(b.x+r[0]+6,b.y+r[1]+6);await page.mouse.down();await page.mouse.move(b.x+r[0]+66,b.y+r[1]+6,{steps:8});await page.mouse.up();await page.waitForTimeout(100);}
 const retimed=await state(page),target=retimed.joints[6].channels[5].keys[1].frame;
 expect(target).toBeGreaterThan(24);expect(retimed.joints[7].channels[5].keys[1].frame).toBe(target);
 await click(page,'Graph editor');await click(page,'Key '+target);
 await page.screenshot({path:'deliverables/timing-curves/graph-before.png'});
 const before=await state(page);expect(before.compareCurves).toBe(true);
 for(const handle of ['In tangent','Out tangent']) {
  const s=await state(page),r=s.widgets[handle],b=await page.locator('iframe').boundingBox();expect(r).toBeTruthy();
  await page.mouse.move(b.x+r[0]+6,b.y+r[1]+6);await page.mouse.down();await page.mouse.move(b.x+r[0]+6,b.y+r[1]-4,{steps:8});await page.mouse.up();await page.waitForTimeout(100);
 }
 let edited=await state(page);const key=edited.joints[6].channels[5].keys[1];expect(key.mode).toBe('cubic');expect(key.inSlope).not.toBe(0);expect(key.outSlope).not.toBe(0);
 await click(page,'Undo');await click(page,'Redo');expect((await state(page)).joints).toEqual(edited.joints);
 await page.screenshot({path:'deliverables/timing-curves/graph-tangents.png'});
 await click(page,'Play');await page.waitForTimeout(300);await click(page,'Play');expect((await state(page)).frame).not.toBe(24);
 {const r=(await state(page)).widgets['Current frame'],b=await page.locator('iframe').boundingBox();await page.mouse.click(b.x+r[0]+12,b.y+r[1]+r[3]/2);await page.keyboard.press('Control+A');await page.keyboard.type('12');await page.keyboard.press('Enter');await expect.poll(async()=>(await state(page)).frame).toBe(12);}
 await fs.writeFile('deliverables/timing-curves/web-state.json',JSON.stringify(await state(page),null,2));
 const download=page.waitForEvent('download');await click(page,'Save project');const file=await download;await file.saveAs('deliverables/timing-curves/human-curves.animation.json');
 const saved=JSON.parse(await fs.readFile('deliverables/timing-curves/human-curves.animation.json'));expect(saved.version).toBe(2);
 await page.frameLocator('iframe').locator('input[type=file]').setInputFiles('deliverables/timing-curves/human-curves.animation.json');await expect.poll(async()=>(await state(page)).joints).toEqual(saved.joints);
});

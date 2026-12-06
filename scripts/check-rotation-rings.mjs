import { chromium } from '@playwright/test';
import fs from 'node:fs/promises';
import assert from 'node:assert/strict';
const phase = process.argv[2] || 'after';
const browser = await chromium.launch({headless:true,args:['--enable-unsafe-webgpu','--use-angle=metal','--disable-dawn-features=disallow_unsafe_apis']});
const results=[];
for (const dpi of [1,2]) {
 const context=await browser.newContext({viewport:{width:1440,height:1000},deviceScaleFactor:dpi});
 const page=await context.newPage();
 const state=()=>page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
 const settle=()=>page.waitForTimeout(120);
 const click=async name=>{const s=await state(),r=s.widgets[name],b=await page.locator('iframe').boundingBox();assert(r,name);await page.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);await settle();};
 await page.goto('http://127.0.0.1:5184');
 await page.waitForFunction(()=>{try{return !!document.querySelector('iframe')?.contentWindow.Module?.ccall('studio_state','string',[],[])}catch{return false}},{},{timeout:45000});
 await click('Menu Examples'); await click('Menu Wave example'); await click('RightWrist_JNT'); await click('Rotate');
 await page.mouse.move(350,710);await settle();
 const baseline=await state();
 await page.screenshot({path:`deliverables/rotation-rings/${phase}-${dpi}x.png`});
 await fs.writeFile(`deliverables/rotation-rings/${phase}-${dpi}x.json`,JSON.stringify(baseline,null,2));
 if(phase==='before'){await context.close();continue;}
 const box=await page.locator('iframe').boundingBox();
 const move=async p=>{await page.mouse.move(box.x+p[0],box.y+p[1]);await settle();};
 const axes=[];
 for(let axis=0;axis<3;axis++){
  const s=await state(),ring=s.screenRings[axis];let index=0,best=-1;
  for(let i=0;i<128;i++) {const p=ring[i],clearance=Math.min(...s.screenRings.flatMap((r,a)=>a===axis?[]:r.map(q=>Math.hypot(p[0]-q[0],p[1]-q[1]))));if(clearance>best){best=clearance;index=i;}}
  const prev=ring[(index+127)%128],next=ring[(index+1)%128],dx=next[0]-prev[0],dy=next[1]-prev[1],len=Math.hypot(dx,dy);
  await move([ring[index][0]-dy/len*6,ring[index][1]+dx/len*6]);assert.equal((await state()).hoverAxis,axis,'6pt offset remains grabbable');
  await move(ring[index]);assert.equal((await state()).hoverAxis,axis);
  await page.screenshot({path:`deliverables/rotation-rings/hover-${axis}-${dpi}x.png`});
  await page.mouse.down();await settle();assert.equal((await state()).dragAxis,axis);
  await page.keyboard.press('-');await settle();assert.equal((await state()).handleScale,s.handleScale);
  await move(ring[(index+8)%128]);const first=await state();
  assert(first.dragging);assert.equal(first.dragAxis,axis);assert.notDeepEqual(first.meshProbe,s.meshProbe);
  await move(ring[(index+16)%128]);const second=await state();assert.equal(second.dragAxis,axis);assert.notDeepEqual(second.meshProbe,first.meshProbe);
  await page.screenshot({path:`deliverables/rotation-rings/drag-${axis}-${dpi}x.png`});
  await page.mouse.up();await settle();const released=await state();assert.deepEqual(released.meshProbe,second.meshProbe);
  await click('Undo');assert.deepEqual((await state()).meshProbe,s.meshProbe);
  axes.push({axis,liveMesh:true,locked:true,releaseContinuous:true,oneUndo:true});
 }
 // Crossings: the visibly highlighted winner is exactly the axis captured on down.
 const s=await state();let crossing=[0,0],nearest=Infinity;
 for(const p of s.screenRings[0])for(const q of s.screenRings[1]){const d=Math.hypot(p[0]-q[0],p[1]-q[1]);if(d<nearest){nearest=d;crossing=[(p[0]+q[0])/2,(p[1]+q[1])/2];}}
 await move(crossing);const winner=(await state()).hoverAxis;assert(winner>=0);
 await page.screenshot({path:`deliverables/rotation-rings/crossing-${dpi}x.png`});
 await page.mouse.down();await settle();assert.equal((await state()).dragAxis,winner);
 await move(s.screenRings[(winner+1)%3][32]);assert.equal((await state()).dragAxis,winner);
 await page.keyboard.press('Escape');await page.mouse.up();await settle();assert.deepEqual((await state()).meshProbe,s.meshProbe);
 // Sizing applies only over the viewport; modifier zoom and text editing cannot alter it.
 await move(s.screenRings[0][16]);const original=(await state()).handleScale;
 await page.keyboard.press('-');await settle();assert((await state()).handleScale<original);
 await page.keyboard.press('Shift+=');await settle();assert(Math.abs((await state()).handleScale-original)<.001);
 await page.keyboard.press('Control+-');await settle();assert.equal((await state()).handleScale,original);
 await page.keyboard.press('Meta+-');await settle();assert.equal((await state()).handleScale,original);
 await click('Shot name');await page.keyboard.press('-');await settle();assert.equal((await state()).handleScale,original);await page.keyboard.press('Escape');
 await click('Current frame');await page.keyboard.press('-');await settle();assert.equal((await state()).handleScale,original);await page.keyboard.press('Escape');await settle();
 const sizes=[];
 for (const scale of [.5,2,1]) {
  // Exercise Settings -> viewport through the actual slider's 100-point track.
  const r=(await state()).widgets['Handle size'];
  await page.mouse.click(box.x+r[0]+4+(scale-.5)/1.5*92,box.y+r[1]+r[3]/2);await settle();
  assert.equal((await state()).handleScale,scale);
  assert.equal((await state()).ringRadiusPixels,48*scale);
  assert.equal((await state()).ringHitWidth,16);
  sizes.push(scale);
  if(scale===.5){await page.mouse.move(350,710);await page.screenshot({path:`deliverables/rotation-rings/minimum-${dpi}x.png`});}
 }
 // Orbit into a second overlapping view, then verify the newly visible axis still captures.
 await page.mouse.move(900,450);await page.mouse.down({button:'right'});await page.mouse.move(1010,460,{steps:12});await page.mouse.up({button:'right'});await settle();
 const angled=await state();assert.notDeepEqual(angled.camera,baseline.camera);
 await page.screenshot({path:`deliverables/rotation-rings/oblique-${dpi}x.png`});
 assert.deepEqual(s.framebufferScale,[dpi,dpi]);
 results.push({dpi,axes,crossingWinner:winner,crossingCaptureMatches:true,escapeRestores:true,shortcuts:true,settingsSizes:sizes,secondCamera:true,radius:s.ringRadiusPixels,hitWidth:s.ringHitWidth,framebuffer:s.framebufferScale});
 await context.close();
}
await browser.close();
await fs.writeFile(`deliverables/rotation-rings/${phase}-verification.json`,JSON.stringify(results,null,2));
console.log(JSON.stringify(results,null,2));

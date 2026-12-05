import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const read=page=>page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function field(page,name,value){const el=page.getByRole('spinbutton',{name,exact:true});await el.fill(String(value));await el.press('Enter');}
test('author shot, retime, curve, undo, recover, reopen, export actual WebGPU video',async({page})=>{
 const errors=[];page.on('pageerror',e=>errors.push(e.message));page.on('console',m=>{if(m.type()==='error')errors.push(m.text());});
 await page.goto('/?legacy=1');await expect(page.getByRole('status')).toContainText('Ready',{timeout:30000});await expect(page).toHaveTitle(/Animation Studio/);
 await expect(page.locator('vite-error-overlay')).toHaveCount(0);

 await page.getByRole('combobox',{name:'Pose editing',exact:true}).selectOption('legacy');
 // Viewport rig-point selection and all three transform tools.
 let native=await read(page);let view=await page.locator("iframe").boundingBox();
 await page.mouse.click(view.x+native.screen[3][0],view.y+native.screen[3][1]);await expect(page.locator(".selection b")).toHaveText("Elbow");
 await page.getByRole("button",{name:"◇ Shoulder JNT",exact:true}).click();
 for(const [tool,axis,channel,expected] of [["Move","X",0,.2],["Rotate","Z",5,10],["Scale","X",6,1.2]]){
   await page.getByRole("button",{name:tool+" tool",exact:true}).click();const handle=page.getByRole("button",{name:tool+" "+axis+" handle",exact:true});const b=await handle.boundingBox();const state=await read(page),tip=state.screenAxes[2]["XYZ".indexOf(axis)],origin=state.screen[2],len=Math.hypot(tip[0]-origin[0],tip[1]-origin[1]),dx=(tip[0]-origin[0])/len*20,dy=(tip[1]-origin[1])/len*20;await page.mouse.move(b.x+b.width/2,b.y+b.height/2);await page.mouse.down();await page.mouse.move(b.x+b.width/2+dx,b.y+b.height/2+dy,{steps:5});await page.mouse.up();expect((await read(page)).evaluated[2][channel]).toBeCloseTo(expected,3);await page.getByRole("button",{name:"Undo",exact:true}).click();
 }
 await page.getByRole("spinbutton",{name:"Scale X",exact:true}).fill("0");await page.getByRole("spinbutton",{name:"Scale X",exact:true}).press("Enter");await expect(page.getByRole("spinbutton",{name:"Scale X",exact:true})).toHaveValue("1");
 // Real UI parent rotation; actual child mesh probes must move, static base stays.
 await page.getByRole('button',{name:'◇ Shoulder JNT',exact:true}).click();const rest=await read(page);
 for(const probe of rest.meshProbe)probe.position.forEach((v,i)=>expect(v).toBeCloseTo(probe.rest[i],5));
 await field(page,'Rotate Z',40);const posed=await read(page);
 const childBefore=rest.meshProbe.find(p=>p.joint===3),childAfter=posed.meshProbe.find(p=>p.joint===3);
 expect(childAfter.position).not.toEqual(childBefore.position);expect(posed.world[3]).not.toEqual(rest.world[3]);
 expect(posed.meshProbe.find(p=>p.joint===1).position).toEqual(rest.meshProbe.find(p=>p.joint===1).position);
 await page.getByRole('button',{name:'Undo',exact:true}).click();expect((await read(page)).meshProbe).toEqual(rest.meshProbe);
 await page.screenshot({path:'/private/tmp/animation-studio-rest.png'});
 await page.getByRole('button',{name:'Key Rotate Z',exact:true}).click();await field(page,'Current frame',25);await field(page,'Rotate Z',60);
 await field(page,'Translate X',.2);await page.getByRole('button',{name:'Key Translate X',exact:true}).click();const tx=(await read(page)).joints[2].channels[0];
 await page.getByRole('button',{name:'Rotate Z key frame 25',exact:true}).click();await field(page,'Key frame',49);
 let doc=await read(page);expect(doc.joints[2].channels[0]).toEqual(tx);expect(doc.joints[2].channels[5].keys.map(k=>k.frame)).toEqual([1,49]);
 await field(page,'Current frame',25);await expect(page.getByRole('spinbutton',{name:'Rotate Z',exact:true})).toHaveValue('30');
 await page.getByRole('button',{name:'Undo',exact:true}).click();expect((await read(page)).joints[2].channels[5].keys[1].frame).toBe(25);
 await page.getByRole('button',{name:'Redo',exact:true}).click();expect((await read(page)).joints[2].channels[5].keys[1].frame).toBe(49);
 // Timeline pointer retiming, followed by undo.
 const diamond=page.getByRole('button',{name:'Rotate Z key frame 49',exact:true});let box=await diamond.boundingBox();await page.mouse.move(box.x+box.width/2,box.y+box.height/2);await page.mouse.down();await page.mouse.move(box.x+box.width/2+80,box.y+box.height/2,{steps:8});await page.mouse.up();doc=await read(page);expect(doc.joints[2].channels[5].keys[1].frame).toBeGreaterThan(49);await page.getByRole('button',{name:'Undo',exact:true}).click();
 await page.getByRole('button',{name:'Graph editor',exact:true}).click();await page.getByRole('button',{name:'Curve key frame 1',exact:true}).click();await page.getByRole('combobox',{name:'Key interpolation'}).selectOption('smooth');
 await field(page,'Current frame',13);await expect(page.getByRole('spinbutton',{name:'Rotate Z',exact:true})).toHaveValue('9.375');
 // Curve pointer editing changes value and time together, undo restores.
 const curveKey=page.getByRole('button',{name:'Curve key frame 49',exact:true});box=await curveKey.boundingBox();await page.mouse.move(box.x+box.width/2,box.y+box.height/2);await page.mouse.down();await page.mouse.move(box.x+box.width/2+40,box.y+box.height/2-10,{steps:5});await page.mouse.up();doc=await read(page);expect(doc.joints[2].channels[5].keys[1].value).toBeGreaterThan(60);await page.getByRole('button',{name:'Undo',exact:true}).click();
 await page.getByRole('button',{name:'Curve key frame 49',exact:true}).click();await page.getByRole('button',{name:'Delete key',exact:true}).click();expect((await read(page)).joints[2].channels[5].keys.length).toBe(1);await page.getByRole('button',{name:'Undo',exact:true}).click();
 await page.getByRole('button',{name:'Play',exact:true}).click();const f=(await read(page)).frame;await expect.poll(async()=>(await read(page)).frame).toBeGreaterThan(f+2);await page.getByRole('button',{name:'Pause',exact:true}).click();
 await field(page,'Shot end frame',49);await page.getByRole('textbox',{name:'Shot name',exact:true}).fill('Reach study');await page.getByRole('textbox',{name:'Shot name',exact:true}).press('Tab');

 // Camera orbit is persisted with the authored shot.
 const cameraBefore=(await read(page)).camera;view=await page.locator("iframe").boundingBox();await page.mouse.move(view.x+view.width-80,view.y+view.height-60);await page.mouse.down({button:"right"});await page.mouse.move(view.x+view.width-50,view.y+view.height-50,{steps:10});await page.mouse.up({button:"right"});await expect.poll(async()=>(await read(page)).camera[0]).toBeGreaterThan(cameraBefore[0]+.1);
 // Save file, new scene, upload same file.
 let pending=page.waitForEvent('download');await page.getByRole('button',{name:'Save project',exact:true}).click();let saved=await pending;await saved.saveAs('/private/tmp/animation-studio-shot.animation.json');const persisted=JSON.parse(await fs.readFile('/private/tmp/animation-studio-shot.animation.json','utf8'));
 await page.getByRole('button',{name:'New shot',exact:true}).click();expect((await read(page)).joints[2].channels[5].keys.length).toBe(0);
 await page.locator('input[type=file]').setInputFiles('/private/tmp/animation-studio-shot.animation.json');await expect(page.getByRole('status')).toContainText('Opened');doc=await read(page);expect(doc.joints).toEqual(persisted.joints);expect(doc.name).toBe('Reach study');expect(doc.camera).toEqual(persisted.camera);
 // Bad files leave authored scene intact.
 await page.locator('input[type=file]').setInputFiles({name:'bad.json',mimeType:'application/json',buffer:Buffer.from('{"format":"wrong"}')});await expect(page.getByRole('status')).not.toContainText('Opened bad');expect((await read(page)).joints).toEqual(persisted.joints);
 await page.reload();await expect(page.getByRole('button',{name:'Restore recovery',exact:true})).toBeVisible({timeout:30000});await page.getByRole('button',{name:'Restore recovery',exact:true}).click();expect((await read(page)).joints).toEqual(persisted.joints);
 await page.getByRole('button',{name:'◇ Shoulder JNT',exact:true}).click();await field(page,'Current frame',25);await page.screenshot({path:'/private/tmp/animation-studio-authored.png'});
 pending=page.waitForEvent('download');await page.getByRole('button',{name:'↗ Export WebM',exact:true}).click();saved=await pending;await saved.saveAs('/private/tmp/animation-studio-shot.webm');await expect(page.getByRole('status')).toContainText('WebM exported');expect((await fs.stat('/private/tmp/animation-studio-shot.webm')).size).toBeGreaterThan(3000);
 expect(errors).toEqual([]);console.log('E2E evidence /private/tmp/animation-studio-{rest,authored}.png; shot.animation.json; shot.webm');
});

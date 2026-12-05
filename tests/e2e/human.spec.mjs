import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const read=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function field(p,name,value){const e=p.getByRole('spinbutton',{name,exact:true});await e.fill(String(value));await e.press('Enter');}
test('robot defaults to explicit pose commits while version 1 projects remain compatible',async({page})=>{
 await page.goto('/?legacy=1');await expect(page.getByRole('status')).toContainText('Ready',{timeout:30000});
 await expect(page.getByRole('combobox',{name:'Pose editing'})).toHaveValue('explicit');
 await page.getByRole('button',{name:'Record pose key',exact:true}).click();await field(page,'Current frame',24);
 await page.getByRole('button',{name:'◇ Shoulder JNT',exact:true}).click();await field(page,'Rotate Z',45);
 expect((await read(page)).joints[2].channels[5].keys).toHaveLength(1);
 await page.getByRole('button',{name:'Record pose key',exact:true}).click();expect((await read(page)).joints[2].channels[5].keys[1].value).toBe(45);
 await page.locator('input[type=file]').setInputFiles('deliverables/reach-study.animation.json');expect((await read(page)).model).toBe('industrial-robot-arm-rigged');
});
test('human explicit full pose, rekey, interpolation, mesh deformation, recovery and video',async({page})=>{
 const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto('/?legacy=1');await expect(page.getByRole('status')).toContainText('Ready',{timeout:30000});
 await page.getByRole('combobox',{name:'New shot character'}).selectOption('portfolio-human-rigged');await page.getByRole('button',{name:'New shot',exact:true}).click();
 let d=await read(page);expect(d.model).toBe('portfolio-human-rigged');expect(d.joints.length).toBe(15);
 const shoulder=d.joints.findIndex(j=>j.name==='RightShoulder_JNT'),knee=d.joints.findIndex(j=>j.name==='LeftKnee_JNT');
 await page.getByRole('button',{name:'Record pose key',exact:true}).click();const rest=await read(page);
 await field(page,'Current frame',24);
 await page.getByRole('button',{name:'◇ RightShoulder JNT',exact:true}).click();await field(page,'Rotate Z',-120);
 await page.getByRole('button',{name:'◇ LeftKnee JNT',exact:true}).click();await field(page,'Rotate X',-35);
 d=await read(page);expect(d.draftCount).toBe(2);expect(d.joints[shoulder].channels[5].keys).toHaveLength(1);expect(d.meshProbe).not.toEqual(rest.meshProbe);
 await page.getByRole('button',{name:'Record pose key',exact:true}).click();d=await read(page);expect(d.draftCount).toBe(0);expect(d.joints[knee].channels[3].keys.map(k=>k.frame)).toEqual([1,24]);
 await field(page,'Rotate X',-45);expect((await read(page)).joints[knee].channels[3].keys[1].value).toBe(-35);
 await page.getByRole('button',{name:'Record pose key',exact:true}).click();expect((await read(page)).joints[knee].channels[3].keys[1].value).toBe(-45);
 await field(page,'Current frame',12);d=await read(page);expect(d.evaluated[shoulder][5]).toBeCloseTo(-120*11/23,4);expect(d.meshProbe).not.toEqual(rest.meshProbe);
 await page.screenshot({path:'deliverables/human-interpolation.png'});
 await page.getByRole('button',{name:'Play',exact:true}).click();const f=(await read(page)).frame;await expect.poll(async()=>(await read(page)).frame).toBeGreaterThan(f+2);await page.getByRole('button',{name:'Pause',exact:true}).click();
 await page.getByRole('button',{name:'Wave example',exact:true}).click();await page.screenshot({path:'deliverables/human-wave.png'});
 let pending=page.waitForEvent('download');await page.getByRole('button',{name:'Save project',exact:true}).click();await(await pending).saveAs('deliverables/human-wave.animation.json');const saved=JSON.parse(await fs.readFile('deliverables/human-wave.animation.json','utf8'));
 await page.getByRole('combobox',{name:'New shot character'}).selectOption('industrial-robot-arm-rigged');await page.getByRole('button',{name:'New shot',exact:true}).click();expect((await read(page)).model).toBe('industrial-robot-arm-rigged');
 await page.locator('input[type=file]').setInputFiles('deliverables/human-wave.animation.json');expect((await read(page)).joints).toEqual(saved.joints);
 await page.reload();await expect(page.getByRole('button',{name:'Restore recovery',exact:true})).toBeVisible({timeout:30000});await page.getByRole('button',{name:'Restore recovery',exact:true}).click();expect((await read(page)).joints).toEqual(saved.joints);
 pending=page.waitForEvent('download');await page.getByRole('button',{name:'↗ Export WebM',exact:true}).click();await(await pending).saveAs('deliverables/human-wave.webm');await expect(page.getByRole('status')).toContainText('WebM exported');expect((await fs.stat('deliverables/human-wave.webm')).size).toBeGreaterThan(3000);
 expect(errors).toEqual([]);
});

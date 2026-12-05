import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
const dir='deliverables/character',fixtures='tests/fixtures/character';
const state=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
test('same layered constrained IK shot: native to WASM exact curves, equivalent pose and skin',async({page})=>{
 await fs.mkdir(dir,{recursive:true});
 const web=JSON.parse(await fs.readFile(fixtures+'/integrated-web-state.json'));
 const exported=JSON.parse(await fs.readFile(fixtures+"/native/native-export-project.animation.json"));
 const input=JSON.parse(await fs.readFile(fixtures+"/integrated-shot.animation.json"));
 expect(exported).toEqual(input);
 const native=JSON.parse(await fs.readFile(fixtures+'/native/native-open-state.json'));
 expect(native.joints).toEqual(web.joints);expect(native.ik).toEqual(web.ik);expect(native.layers).toEqual(web.layers);expect(native.constraints).toEqual(web.constraints);
 for(let j=0;j<web.world.length;j++)for(let i=0;i<16;i++)expect(Math.abs(native.world[j][i]-web.world[j][i])).toBeLessThan(5e-5);
 await page.goto('/');await expect.poll(async()=>{try{return(await state(page)).ready}catch{return false}},{timeout:30000}).toBe(true);
 await page.frameLocator('iframe').locator('#project-file').setInputFiles(fixtures+'/native/native-roundtrip.animation.json');await page.waitForTimeout(300);const reopened=await state(page);expect(reopened.joints).toEqual(web.joints);expect(reopened.ik).toEqual(web.ik);expect(reopened.layers).toEqual(web.layers);expect(reopened.constraints).toEqual(web.constraints);
 for(let j=0;j<web.world.length;j++)for(let i=0;i<16;i++)expect(Math.abs(reopened.world[j][i]-web.world[j][i])).toBeLessThan(5e-5);
 for(let j=0;j<web.meshProbe.length;j++)for(let i=0;i<3;i++)expect(Math.abs(reopened.meshProbe[j].position[i]-native.meshProbe[j].position[i])).toBeLessThan(5e-5);
 await fs.writeFile(dir+'/roundtrip-evidence.json',JSON.stringify({webFrame:web.frame,nativeFrame:native.frame,reopenedFrame:reopened.frame,joints:web.joints.length,ik:web.ik.length,layers:web.layers.length,constraints:web.constraints.length,tolerance:5e-5,maxWorldError:Math.max(...web.world.flatMap((m,j)=>m.map((v,i)=>Math.abs(v-native.world[j][i])))),maxSkinError:Math.max(...reopened.meshProbe.flatMap((p,j)=>p.position.map((v,i)=>Math.abs(v-native.meshProbe[j].position[i]))))},null,2));await page.screenshot({path:dir+'/web-from-native.png'});
});

import {test,expect} from '@playwright/test';
import fs from 'node:fs/promises';
import {execFileSync} from 'node:child_process';
test('GPU failure is explicit and restores the shot without a CPU fallback',async({page})=>{
 await page.goto('/');const state=()=>page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
 await expect.poll(async()=>{try{return(await state()).ready}catch{return false}}).toBe(true);
 async function click(key){await expect.poll(async()=>!!(await state()).widgets[key]).toBe(true);const r=(await state()).widgets[key],b=await page.locator('iframe').boundingBox();await page.mouse.click(b.x+r[0]+20,b.y+r[1]+r[3]/2);await page.waitForTimeout(160);}
 await click('Menu Rendering');await click('Menu Render Settings');await click('Render engine RayTracing');await click('Ray backend GPU');
 const before=await state();let downloads=0;page.on('download',()=>downloads++);
 await page.locator('iframe').evaluate(el=>{el.contentWindow.studioComputeRay=async()=>{throw Error('Injected device loss');};});
 await click('Menu File');await click('Menu Export video...');
 await expect.poll(async()=>page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult?.completed)).toBe(false);
 const result=await page.locator('iframe').evaluate(el=>el.contentWindow.studioExportResult);expect(result.error).toContain('Injected device loss');expect(result.frames).toBe(0);
 expect(downloads).toBe(0);const after=await state();expect(after.frame).toBe(before.frame);expect(after.end).toBe(before.end);expect(after.rendering.rayBackend).toBe('GPU');expect(after.exporting).toBe(false);
});
test('Core packet WGSL parity: materials, point lights, shadows, reflections and sampling',async({page})=>{
 test.setTimeout(180000);
 const build='/private/tmp/studio-gpu-comparison-cmake';
 execFileSync('cmake',['-S','native','-B',build]);execFileSync('cmake',['--build',build,'--target','studio_gpu_contract_tests','-j4']);
 const fixture='/private/tmp/studio-gpu-contract.json';execFileSync(build+'/studio_gpu_contract_tests',[fixture]);const cases=JSON.parse(await fs.readFile(fixture,'utf8'));
 await page.goto('/');await expect.poll(async()=>page.locator('iframe').evaluate(el=>!!el.contentWindow.Module?.ccall)).toBe(true);
 const result=await page.locator('iframe').evaluate(async(el,cases)=>{
  const w=el.contentWindow;const results=[];
  for(const c of cases){const out=new Uint8Array(c.rgba.length);await w.studioComputeRay([new Float32Array(c.faces),new Float32Array(c.nodes),new Float32Array(c.parameters),new Float32Array(c.lights),new Uint32Array(c.texture)],out);
   let sum=0,max=0,large=0;for(let i=0;i<out.length;i++){if(i%4===3)continue;const d=Math.abs(out[i]-c.rgba[i]);sum+=d;max=Math.max(max,d);if(d>10)large++;}results.push({variant:c.variant,mae:sum/(out.length/4*3),max,large});
  }return results;
 },cases);
 for(const r of result){expect(r.mae,JSON.stringify(r)).toBeLessThan(.1);expect(r.large,JSON.stringify(r)).toBeLessThan(30);}
 const system=await page.locator("iframe").evaluate(el=>el.contentWindow.studioRaySystem);
 console.log(JSON.stringify({system,cases:result}));
});

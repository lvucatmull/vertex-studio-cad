import {test,expect} from '@playwright/test';
const read=p=>p.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])));
async function click(p,name){let s=await read(p),r=s.widgets[name],b=await p.locator('iframe').boundingBox();expect(r,name).toBeTruthy();
 if(name==='Record pose key'&&p.viewportSize().height<800){await p.mouse.move(b.x+b.width-80,b.y+240);await p.mouse.wheel(0,180);await p.waitForTimeout(150);r=(await read(p)).widgets[name];}
 await p.mouse.click(b.x+r[0]+Math.min(r[2]/2,45),b.y+r[1]+r[3]/2);await p.waitForTimeout(100);
}
for(const [width,height] of [[1440,1000],[960,700],[800,600]])test(`lamp edit and playback at ${width}x${height}`,async({page})=>{
 await page.setViewportSize({width,height});await page.goto('/');
 await expect.poll(async()=>{try{return(await read(page)).ready}catch{return false}},{timeout:45000}).toBe(true);
 await page.frameLocator('iframe').locator('#project-file').setInputFiles('/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json');
 await page.locator('iframe').evaluate(el=>el.contentWindow.Module.ccall('studio_command','number',['string'],[JSON.stringify({op:'seek',frame:148})]));
 await click(page,'LowerArm_JNT');expect((await read(page)).selected).toBe(2);
 await click(page,'Rotate Z');await page.keyboard.press('Control+A');await page.keyboard.type('35');await page.keyboard.press('Enter');
 await expect.poll(async()=>(await read(page)).evaluated[2][5]).toBeCloseTo(35,2);
 await click(page,'Record pose key');expect((await read(page)).joints[2].channels[5].keys.some(k=>k.frame===148&&k.value===35)).toBe(true);
 await page.mouse.click(width/2,135);await page.keyboard.press('Control+z');await page.waitForTimeout(100);
 expect((await read(page)).joints[2].channels[5].keys.some(k=>k.frame===148&&k.value===35)).toBe(false);
 const before=await read(page);expect(before.viewportProjection.gate[2]).toBeGreaterThan(220);expect(before.viewportProjection.gate[3]).toBeGreaterThan(160);
 await click(page,'Play');await expect.poll(async()=>(await read(page)).frame).toBeGreaterThan(150);
 await page.keyboard.press('Space');await expect.poll(async()=>(await read(page)).playing).toBe(false);
 const end=await read(page),r=end.widgets['Playback range'];expect(r[1]+r[3]).toBeLessThanOrEqual(height);
 await page.screenshot({path:`/private/tmp/studio-ui-after/workflow-${width}x${height}.png`});
});

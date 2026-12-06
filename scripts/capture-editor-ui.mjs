import {chromium} from '@playwright/test';
import fs from 'node:fs/promises';
const phase=process.argv[2]||'before',output='/private/tmp/studio-ui-'+phase;
await fs.mkdir(output,{recursive:true});
const browser=await chromium.launch({channel:'chrome',headless:true,args:['--enable-unsafe-webgpu','--use-angle=metal','--disable-dawn-features=disallow_unsafe_apis']});
try{for(const [width,height] of [[1440,1000],[960,700],[800,600]]){
 const page=await browser.newPage({viewport:{width,height}});
 await page.goto('http://127.0.0.1:5187');
 await page.waitForFunction(()=>{try{return JSON.parse(document.querySelector('iframe').contentWindow.Module.ccall('studio_state','string',[],[])).ready}catch{return false}},{},{timeout:45000});
 await page.frameLocator('iframe').locator('#project-file').setInputFiles('/Users/seongjoo/Movies/Animation Studio/Lamp Left Forward/lamp-left-forward.animation.json');
 await page.locator('iframe').evaluate(el=>{for(const c of [{op:'seek',frame:148},{op:'select',joint:2}])el.contentWindow.Module.ccall('studio_command','number',['string'],[JSON.stringify(c)])});
 await page.waitForTimeout(250);
 await page.screenshot({path:output+`/lamp-${width}x${height}.png`});
 await fs.writeFile(output+`/lamp-${width}x${height}.json`,await page.locator('iframe').evaluate(el=>el.contentWindow.Module.ccall('studio_state','string',[],[])));
 await page.close();
}}finally{await browser.close();}
console.log(output);

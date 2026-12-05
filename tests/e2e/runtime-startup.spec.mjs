import {test,expect} from '@playwright/test';
test('WASM startup exports stay safe while WebGPU initializes',async({browser})=>{
 for(let i=0;i<4;i++){
  const page=await browser.newPage({viewport:{width:1440,height:900}}),errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.goto('/');
  await expect.poll(async()=>{try{return await page.locator('iframe').evaluate(el=>JSON.parse(el.contentWindow.Module.ccall('studio_state','string',[],[])).ready)}catch{return false}},{timeout:30000,message:'startup '+i}).toBe(true);
  expect(errors).toEqual([]);await page.close();
 }
});

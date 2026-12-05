import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import '../platform/web/command-bridge.js';
function fake(fail=false){
 const heap=new Uint8Array(4*1024*1024);heap.fill(0xa5,0,65536);const freed=[];
 return {HEAPU8:heap,freed,lengthBytesUTF8:s=>new TextEncoder().encode(s).length,stringToUTF8:(s,p,n)=>{const bytes=new TextEncoder().encode(s);assert(bytes.length<n);heap.set(bytes,p);heap[p+bytes.length]=0;},_malloc:n=>{assert(n<heap.length-65536);return 65536;},_free:p=>freed.push(p),
  ccall:(name,ret,args,values)=>{assert.deepEqual(args,['number']);assert.equal(name,'studio_command');if(fail)throw Error('parse failure');let end=values[0];while(heap[end])end++;return JSON.stringify({received:JSON.parse(new TextDecoder().decode(heap.subarray(values[0],end)))});}};
}
test('real 1440-key UI shot is marshalled on heap without touching WASM stack',async()=>{
 const data=JSON.parse(await fs.readFile(new URL('./fixtures/hop-study.animation.json',import.meta.url),'utf8')),module=fake();
 const result=globalThis.studioInvokeCommand(module,{op:'load',data});assert.deepEqual(result.received.data,data);assert(module.HEAPU8.subarray(0,65536).every(x=>x===0xa5));assert.deepEqual(module.freed,[65536]);
});
test('maximum embedded RGBA payload uses heap and frees it on both paths',()=>{
 const command={op:'renderSettings',settings:{width:512,height:512,pixels:'ff0000ff'.repeat(512*512)}};
 const module=fake();assert.deepEqual(globalThis.studioInvokeCommand(module,command).received,command);assert(module.HEAPU8.subarray(0,65536).every(x=>x===0xa5));
 const failure=fake(true);assert.throws(()=>globalThis.studioInvokeCommand(failure,command),/parse failure/);assert.deepEqual(failure.freed,[65536]);
});

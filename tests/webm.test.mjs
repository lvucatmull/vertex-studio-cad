import test from 'node:test';import assert from 'node:assert/strict';
import '../platform/web/webm.js';
test('VP9 mux uses each encoded frame once at its authored microsecond PTS',()=>{
 const frames=Array.from({length:288},(_,i)=>({timestamp:Math.round(i*1e6/24),key:i===0,data:new Uint8Array([i&255,3,7])}));
 const data=globalThis.studioWebM({width:1280,height:720,fps:24,frames});assert.equal(Buffer.from(data).subarray(0,4).toString('hex'),'1a45dfa3');
 let clusters=0;for(let i=0;i<data.length-4;i++)if(data[i]===0x1f&&data[i+1]===0x43&&data[i+2]===0xb6&&data[i+3]===0x75)clusters++;assert.equal(clusters,288);
 const bad=frames.map(f=>({...f}));bad[126].timestamp=bad[125].timestamp;assert.throws(()=>globalThis.studioWebM({width:1280,height:720,fps:24,frames:bad}),/Missing or out-of-order/);
});

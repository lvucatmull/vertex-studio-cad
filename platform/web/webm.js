// Minimal single VP9 video-track WebM muxer. No frame duplication or retiming.
// TimestampScale is 1000 ns (one microsecond), one cluster per encoded frame.
globalThis.studioWebM = (()=>{
 const join=parts=>{const out=new Uint8Array(parts.reduce((n,p)=>n+p.length,0));let offset=0;for(const p of parts){out.set(p,offset);offset+=p.length;}return out;};
 const bytes=n=>{const a=[];do{a.unshift(n%256);n=Math.floor(n/256);}while(n);return new Uint8Array(a);};
 const size=n=>{for(let width=1;width<=8;width++)if(n<2**(7*width)-1){const a=new Uint8Array(width);let left=n;for(let i=width-1;i>=0;i--){a[i]=left%256;left=Math.floor(left/256);}a[0]|=1<<(8-width);return a;}throw Error('WebM element is too large');};
 const element=(id,data)=>join([bytes(id),size(data.length),data]);
 const uint=(id,n)=>element(id,bytes(n));
 const str=(id,s)=>element(id,new TextEncoder().encode(s));
 const float=(id,n)=>{const a=new Uint8Array(8);new DataView(a.buffer).setFloat64(0,n);return element(id,a);};
 return function({width,height,fps,frames}){
  if(!frames.length||!Number.isInteger(fps)||fps<1)throw Error('No encoded frames');
  for(let i=0;i<frames.length;i++)if(frames[i].timestamp!==Math.round(i*1e6/fps))throw Error('Missing or out-of-order encoded frame');
  const header=element(0x1a45dfa3,join([uint(0x4286,1),uint(0x42f7,1),uint(0x42f2,4),uint(0x42f3,8),str(0x4282,'webm'),uint(0x4287,4),uint(0x4285,2)]));
  const info=element(0x1549a966,join([uint(0x2ad7b1,1000),float(0x4489,Math.round(frames.length*1e6/fps)),str(0x4d80,'Animation Studio'),str(0x5741,'Animation Studio')]));
  const video=element(0xe0,join([uint(0xb0,width),uint(0xba,height)]));
  const track=element(0x1654ae6b,element(0xae,join([uint(0xd7,1),uint(0x73c5,1),uint(0x83,1),uint(0x9c,0),str(0x86,'V_VP9'),uint(0x23e383,Math.round(1e9/fps)),video])));
  const clusters=frames.map(f=>element(0x1f43b675,join([uint(0xe7,f.timestamp),element(0xa3,join([new Uint8Array([0x81,0,0,f.key?0x80:0]),f.data]))])));
  return join([header,element(0x18538067,join([info,track,...clusters]))]);
 };
})();

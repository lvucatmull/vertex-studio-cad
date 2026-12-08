import fs from 'node:fs/promises';
const dir='tests/fixtures/import';await fs.mkdir(dir,{recursive:true});
const positions=[-.5,0,-.5,.5,0,-.5,.5,1,-.5,-.5,1,-.5,-.5,0,.5,.5,0,.5,.5,1,.5,-.5,1,.5];
const indices=[0,2,1,0,3,2,4,5,6,4,6,7,0,1,5,0,5,4,3,7,6,3,6,2,0,4,7,0,7,3,1,2,6,1,6,5];
const binary=Buffer.alloc(positions.length*4+indices.length*2);positions.forEach((v,i)=>binary.writeFloatLE(v,i*4));indices.forEach((v,i)=>binary.writeUInt16LE(v,positions.length*4+i*2));
const data={asset:{version:'2.0'},scene:0,scenes:[{nodes:[0]}],nodes:[{name:'Cube',mesh:0,translation:[0,2.5,1],scale:[.9,.9,.9]}],meshes:[{primitives:[{attributes:{POSITION:0},indices:1,material:0,mode:4}]}],materials:[{pbrMetallicRoughness:{baseColorFactor:[.9,.12,.06,1],metallicFactor:0,roughnessFactor:1}}],buffers:[{byteLength:binary.length}],bufferViews:[{buffer:0,byteOffset:0,byteLength:positions.length*4},{buffer:0,byteOffset:positions.length*4,byteLength:indices.length*2}],accessors:[{bufferView:0,componentType:5126,count:8,type:'VEC3',min:[-.5,0,-.5],max:[.5,1,.5]},{bufferView:1,componentType:5123,count:indices.length,type:'SCALAR'}]};
async function write(name,d){let json=Buffer.from(JSON.stringify(d));json=Buffer.concat([json,Buffer.alloc((4-json.length%4)%4,32)]);const header=Buffer.alloc(20);header.writeUInt32LE(0x46546c67);header.writeUInt32LE(2,4);header.writeUInt32LE(28+json.length+binary.length,8);header.writeUInt32LE(json.length,12);header.writeUInt32LE(0x4e4f534a,16);const chunk=Buffer.alloc(8);chunk.writeUInt32LE(binary.length);chunk.writeUInt32LE(0x004e4942,4);await fs.writeFile(dir+'/'+name,Buffer.concat([header,json,chunk,binary]));}
await write('import-cube.glb',data);const skin=structuredClone(data);skin.skins=[{joints:[0]}];await write('unsupported-skin.glb',skin);await fs.writeFile(dir+'/broken.glb','broken GLB');
console.log(dir);

// Independent weighted character fixture: non-joint parent, transformed mesh,
// non-identity inverse binds, blended influences and a one-second source clip.
{
 const chunks=[],views=[],accessors=[];
 function accessor(values,width,type){const buffer=Buffer.alloc(values.length*4);values.forEach((v,i)=>type===5125?buffer.writeUInt32LE(v,i*4):buffer.writeFloatLE(v,i*4));const offset=chunks.reduce((n,b)=>n+b.length,0);views.push({buffer:0,byteOffset:offset,byteLength:buffer.length});chunks.push(buffer);accessors.push({bufferView:views.length-1,componentType:type,count:values.length/width,type:({1:"SCALAR",3:"VEC3",4:"VEC4",16:"MAT4"})[width]});return accessors.length-1;}
 const pos=accessor([0,0,0,1,0,0,0,1,0],3,5126),normal=accessor([0,0,1,0,0,1,0,0,1],3,5126);
 // mesh world x=2, joint root world x=1, tip world x=1 y=1
 const ids=accessor([0,1,0,0,0,1,0,0,0,1,0,0],4,5125);accessors[ids].componentType=5123;const idBytes=Buffer.alloc(24);[0,1,0,0,0,1,0,0,0,1,0,0].forEach((v,i)=>idBytes.writeUInt16LE(v,i*2));chunks[ids]=Buffer.concat([idBytes,Buffer.alloc(24)]);views[ids].byteLength=24;
 const weights=accessor([1,0,0,0,.5,.5,0,0,0,1,0,0],4,5126);
 const ibm=accessor([1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,1,1,0,0,0,0,1,0,0,0,0,1,0,1,-1,0,1],16,5126);
 const times=accessor([0,1],1,5126);accessors[times].min=[0];accessors[times].max=[1];
 const translations=accessor([0,1,0,0,2,0],3,5126);
 const d={asset:{version:"2.0",generator:"Independent import regression fixture"},scene:0,scenes:[{nodes:[0,3]}],nodes:[{name:"Offset",translation:[1,0,0],children:[1]},{name:"Root",children:[2]},{name:"Tip",translation:[0,1,0]},{name:"Mesh",mesh:0,skin:0,translation:[2,0,0]}],skins:[{joints:[1,2],inverseBindMatrices:ibm}],meshes:[{primitives:[{attributes:{POSITION:pos,NORMAL:normal,JOINTS_0:ids,WEIGHTS_0:weights},material:0}]}],materials:[{pbrMetallicRoughness:{baseColorFactor:[.1,.7,.3,1],metallicFactor:0,roughnessFactor:1}}],animations:[{name:"Reach",samplers:[{input:times,output:translations,interpolation:"LINEAR"}],channels:[{sampler:0,target:{node:2,path:"translation"}}]}],buffers:[{byteLength:chunks.reduce((n,b)=>n+b.length,0)}],bufferViews:views,accessors};
 accessors[pos].min=[0,0,0];accessors[pos].max=[1,1,0];
 async function emit(name){let json=Buffer.from(JSON.stringify(d));json=Buffer.concat([json,Buffer.alloc((4-json.length%4)%4,32)]);const bin=Buffer.concat(chunks),header=Buffer.alloc(20),tail=Buffer.alloc(8);header.writeUInt32LE(0x46546c67);header.writeUInt32LE(2,4);header.writeUInt32LE(28+json.length+bin.length,8);header.writeUInt32LE(json.length,12);header.writeUInt32LE(0x4e4f534a,16);tail.writeUInt32LE(bin.length);tail.writeUInt32LE(0x004e4942,4);await fs.writeFile(dir+"/"+name,Buffer.concat([header,json,tail,bin]));}
 await emit("weighted-character.glb");
 const reach=structuredClone(d.animations[0]);

 d.animations[0].samplers[0].interpolation="STEP";await emit("weighted-step.glb");
 const cubic=accessor([0,0,0,0,1,0,0,0,0,0,0,0,0,2,0,0,0,0],3,5126);d.animations[0].samplers[0]={input:times,output:cubic,interpolation:"CUBICSPLINE"};d.buffers[0].byteLength=chunks.reduce((n,b)=>n+b.length,0);await emit("weighted-cubic.glb");
 const rotations=accessor([0,0,0,1,0,0,Math.SQRT1_2,Math.SQRT1_2],4,5126);d.animations[0].samplers[0]={input:times,output:rotations,interpolation:"LINEAR"};d.animations[0].channels[0].target.path="rotation";d.buffers[0].byteLength=chunks.reduce((n,b)=>n+b.length,0);await emit("weighted-rotation.glb");
 const turnTimes=accessor(Array.from({length:49},(_,i)=>i/24),1,5126);accessors[turnTimes].min=[0];accessors[turnTimes].max=[2];
 const turn=accessor(Array.from({length:49},(_,i)=>[0,0,Math.sin(i/48*Math.PI/4),Math.cos(i/48*Math.PI/4)]).flat(),4,5126);
 d.animations=[reach];d.animations.push({name:"Turn",samplers:[{input:turnTimes,output:turn,interpolation:"LINEAR"}],channels:[{sampler:0,target:{node:2,path:"rotation"}}]});
 d.buffers[0].byteLength=chunks.reduce((n,b)=>n+b.length,0);await emit("weighted-multiclip.glb");
 d.animations[1].name="Reach";d.animations.push({...structuredClone(reach),name:""});await emit("weighted-duplicate-clips.glb");
 d.animations=[reach];
}

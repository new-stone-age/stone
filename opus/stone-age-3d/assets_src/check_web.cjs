/* Offline consistency check. Run from any directory with a recent Node.js. */
'use strict';

const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const zlib=require('node:zlib');
const read=name=>fs.readFileSync(path.join(__dirname,'..',name));
const unpack=str=>zlib.gunzipSync(Buffer.from(str,'base64'));

require('../web/kernel.js');
require('../web/models.js');
const {solsticeKernel:pack,solsticeOffline:models}=globalThis;
const wasm=read('web/solstice_sim.wasm');
assert.deepEqual(Buffer.from(pack.wasm,'base64'),wasm,'Run assets_src/pack_web.py after rebuilding WASM');
const kernel=new WebAssembly.Module(wasm);
assert.deepEqual(WebAssembly.Module.imports(kernel),[]);
const stone=new WebAssembly.Instance(kernel,{}).exports;
const source=read('src/shaders.stone').toString();
const blocks=Object.fromEntries([...source.matchAll(/pub const (\w+): str = """([\s\S]*?)"""/g)]
  .map(([,name,code])=>[name,code]));
assert(Object.keys(blocks).length>=13);
assert.deepEqual(pack.shaders,blocks,'Shader bundle is stale');
assert.equal(stone.wood_cost(2n),10n);
assert.equal(stone.flint_cost(2n),4n);
assert.equal(stone.stone_cost(4n),18n);
assert.equal(stone.compute_era(3n,5n,6n,30n),3n);
assert(stone.next_fuel(50,.2,.08)<stone.next_fuel(50,.8,.08));
assert(stone.obstacle_margin(4n,0,0,1,0,.3)>0);
assert(stone.obstacle_margin(4n,2,0,1,0,.3)<0);
for (let x=-27;x<=27;x+=3) {
  const z=stone.river_center_z(x);
  assert.equal(stone.trail_ground(x,z,.25),0n);
  assert.equal(stone.ground_status(1n,x,z),Math.hypot(x,z)>31?1n:2n);
  for (const offset of [-13,0,12]) {
    const y=z+offset;
    const normal=['x','y','z'].map(axis=>stone['terrain_normal_'+axis](x,y));
    assert(Math.abs(Math.hypot(...normal)-1)<1e-7);
  }
}
for (let id=0n;id<4n;id++) {
  for (let t=0;t<46;t+=.25) {
    const x=stone.mammoth_x(id,t), z=stone.mammoth_z(id,t);
    assert(stone.terrain_height(x,z)>.05);
  }
}
for (const [key,stride] of Object.entries({props:48,hearth:48,layout:32,forest:48,rocks:48})) {
  const data=unpack(pack[key]);
  assert(data.length>0 && data.length%stride===0,key+' stride');
  if (key!=='layout') continue;
  for (let i=0;i<data.length;i+=stride) {
    const x=data.readFloatLE(i+4), z=data.readFloatLE(i+12);
    assert(Math.abs(data.readFloatLE(i+8)-stone.terrain_height(x,z))<.002,'Layout and terrain differ');
  }
}

function geometry(buffer) {
  assert.equal(buffer.toString('ascii',0,4),'glTF');
  assert.equal(buffer.readUInt32LE(4),2);
  assert.equal(buffer.length,buffer.readUInt32LE(8));
  const end=20+buffer.readUInt32LE(12);
  assert.equal(buffer.toString('ascii',16,20),'JSON');
  assert.equal(buffer.toString('ascii',end+4,end+8),'BIN\0');
  assert.equal(buffer.readUInt32LE(end),buffer.length-end-8);
  const doc=JSON.parse(buffer.subarray(20,end));
  assert.equal(doc.asset.version,'2.0');
  assert.equal(doc.nodes.length,1);
  assert.equal(doc.meshes.length,1);
  assert.equal(doc.meshes[0].primitives.length,1);
  const prim=doc.meshes[0].primitives[0];
  const material=doc.materials[prim.material];
  assert.equal(material.occlusionTexture.index,material.pbrMetallicRoughness.metallicRoughnessTexture.index);
  const binary=buffer.subarray(end+8);
  function view(i) {
    const {buffer,byteOffset=0,byteLength}=doc.bufferViews[i];
    assert.equal(buffer,0);
    assert(byteOffset>=0 && byteLength>0 && byteOffset+byteLength<=binary.length);
    return binary.subarray(byteOffset,byteOffset+byteLength);
  }
  const attrs=prim.attributes, vertices=doc.accessors[attrs.POSITION].count;
  for (const [name,type] of Object.entries({POSITION:'VEC3',NORMAL:'VEC3',TEXCOORD_0:'VEC2',
                                           TANGENT:'VEC4',COLOR_0:'VEC4',_PART:'SCALAR'})) {
    const a=doc.accessors[attrs[name]];
    assert.equal(a.type,type);
    assert.equal(a.count,vertices);
    const stream=view(a.bufferView);
    if (a.componentType===5126) {
      for (let i=0;i<stream.length;i+=4) assert(Number.isFinite(stream.readFloatLE(i)));
    }
  }
  const index=doc.accessors[prim.indices], data=view(index.bufferView);
  assert.equal(index.count%3,0);
  const size=({5121:1,5123:2,5125:4})[index.componentType];
  assert.equal(data.length,index.count*size);
  for (let i=0;i<index.count;i++) assert(data.readUIntLE(i*size,size)<vertices);
  let low=null;
  if (prim.extras?.solsticeLowIndices!==undefined) {
    const lod=doc.accessors[prim.extras.solsticeLowIndices];
    low=view(lod.bufferView);
    assert.equal(lod.componentType,5123);
    assert.equal(low.length,lod.count*2);
    assert(lod.count%3===0 && lod.count<index.count);
    for (let i=0;i<lod.count;i++) assert(low.readUInt16LE(2*i)<vertices);
  }
  assert.equal(doc.images.length,3);
  const sizes=doc.images.map(image=>{
    const pic=view(image.bufferView);
    assert.equal(image.mimeType,'image/png');
    assert.equal(pic.toString('hex',0,8),'89504e470d0a1a0a');
    assert.equal(pic.toString('ascii',pic.length-8,pic.length-4),'IEND');
    return [pic.readUInt32BE(16),pic.readUInt32BE(20)];
  });
  assert.deepEqual(sizes[1],sizes[0]);
  assert.deepEqual(sizes[2],sizes[0]);
  return {triangles:index.count/3,vertices,indices:data,low,size:sizes[0]};
}

const expected=['boulder','hunter','lodge','mammoth','monolith','spruce','stag','trilithon'];
assert.deepEqual(Object.keys(models).sort(),expected);
let triangles=0, bytes=0;
for (const name of expected) {
  const glb=read('assets/'+name+'.glb'), full=geometry(glb), small=geometry(unpack(models[name]));
  assert.deepEqual(full.indices,small.indices,name+' topology');
  assert.deepEqual(full.low,small.low,name+' low detail indices');
  assert.equal(Boolean(full.low),name==='spruce'||name==='boulder');
  assert.equal(full.vertices,small.vertices,name+' vertex count');
  assert(full.size[0]>small.size[0]);
  triangles+=full.triangles;
  bytes+=glb.length;
  console.log(name.padEnd(12),String(full.triangles).padStart(6),'triangles',full.size.join('x'),'→',small.size.join('x'));
}
console.log('Verified',triangles,'triangles,',bytes,'GLB bytes,',wasm.length,
            'WASM bytes, 0 imports and',Object.keys(blocks).length,'shared shader strings');

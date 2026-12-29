/* Browser host for the Stone-generated render data and GLSL. No network
 * dependencies. The HTTP and file paths end in exactly the same GLB reader. */
'use strict';

globalThis.SolsticeRenderer = (() => {
  const {sin, cos, sqrt, abs, min, max, hypot, floor} = Math;
  const clamp = (x,lo,hi) => max(lo,min(hi,x));
  const vec = (a,b,k) => [a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k];
  const dot = (a,b) => a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
  const cross = (a,b) => [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
  const norm = v => v.map(x => x/(hypot(...v)||1));
  function multiply(a,b) {
    const out = new Float32Array(16);
    for (let c=0;c<16;c+=4) for (let j=0;j<4;j++) {
      out[c+j]=a[j]*b[c]+a[j+4]*b[c+1]+a[j+8]*b[c+2]+a[j+12]*b[c+3];
    }
    return out;
  }
  function view(eye,f,up=[0,1,0]) {
    const r=norm(cross(f,up)), u=cross(r,f);
    return [r[0],u[0],-f[0],0,r[1],u[1],-f[1],0,r[2],u[2],-f[2],0,
            -dot(eye,r),-dot(eye,u),dot(eye,f),1];
  }
  function perspective(fov,aspect,n=.18,f=290) {
    const y=1/Math.tan(fov*.5);
    return [y/aspect,0,0,0,0,y,0,0,0,0,(f+n)/(n-f),-1,0,0,2*f*n/(n-f),0];
  }
  function lens(camera,aspect,terrain,mirror=false) {
    const {x,y,z,yaw,pitch,dist,fov,walk}=camera;
    const sx=sin(yaw), cz=cos(yaw);
    const ex=walk?x:x+sx*cos(pitch)*dist, ez=walk?z:z+cz*cos(pitch)*dist;
    const ground=max(terrain(ex,ez),0);
    const height=walk?ground+1.73:max(ground+.45,y+sin(pitch)*dist);
    const eye=[ex,mirror?-height:height,ez];
    const angle=(walk?pitch:Math.atan2(height-y,dist*cos(pitch)))*(mirror?-1:1);
    const forward=[-sx*cos(angle),-sin(angle),-cz*cos(angle)];
    const right=[cz,0,-sx], up=cross(right,forward);
    const vp=multiply(perspective(fov,aspect),view(eye,forward));
    return {eye,forward,right,up,vp,aspect,tangent:Math.tan(fov*.5)};
  }

  const bytes = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
  async function inflate(s) {
    if (!globalThis.DecompressionStream) throw Error('This edition needs gzip support in the browser.');
    const stream=new Blob([bytes(s)]).stream().pipeThrough(new DecompressionStream('gzip'));
    return new Response(stream).arrayBuffer();
  }
  async function unpackMesh(s) {
    const a=new Uint8Array(await inflate(s)), n=a.length/16;
    if (!Number.isInteger(n) || n%3) throw Error('Invalid scenery stream');
    const out=new Float32Array(a.length);
    for (let i=0,j=0;i<n;i++,j+=16) {
      for (let k=0;k<3;k++) {
        const q=i+k*2*n;
        out[j+k]=((a[q]+(a[q+n]<<8))<<16>>16)/512;
        out[j+4+k]=(a[i+(7+k)*n]<<24>>24)/127;
      }
      out[j+3]=a[i+n*6];
      for (let k=0;k<5;k++) out[j+7+k]=a[i+(10+k)*n]/255;
      out[j+11]*=4;
      out[j+12]=a[i+15*n]&1;
      out[j+13]=a[i+15*n]>>1;
    }
    return out;
  }

  function program(gl,vs,fs,name,fast) {
    const preamble='#version 300 es\nprecision highp float;\nprecision highp int;\n'+
      'precision highp sampler2D;\nprecision highp samplerCube;\n'+(fast?'#define FAST_RENDER 1\n':'');
    const id=gl.createProgram();
    for (const [type,source] of [[gl.VERTEX_SHADER,vs],[gl.FRAGMENT_SHADER,fs]]) {
      const shader=gl.createShader(type);
      gl.shaderSource(shader,preamble+source);
      gl.compileShader(shader);
      if (!gl.getShaderParameter(shader,gl.COMPILE_STATUS)) throw Error(name+' '+gl.getShaderInfoLog(shader));
      gl.attachShader(id,shader);
      gl.deleteShader(shader);
    }
    gl.linkProgram(id);
    if (!gl.getProgramParameter(id,gl.LINK_STATUS)) throw Error(name+' '+gl.getProgramInfoLog(id));
    const locations=new Map();
    const loc=key => {
      if (!locations.has(key)) locations.set(key,gl.getUniformLocation(id,key));
      return locations.get(key);
    };
    return {
      use:()=>gl.useProgram(id),
      i:(k,x)=>gl.uniform1i(loc(k),x), f:(k,x)=>gl.uniform1f(loc(k),x),
      pair:(k,x,y)=>gl.uniform2f(loc(k),x,y), xyz:(k,v)=>gl.uniform3fv(loc(k),v),
      four:(k,v)=>gl.uniform4fv(loc(k),v),
      mat:(k,m)=>gl.uniformMatrix4fv(loc(k),false,m), lights:array=>{
        gl.uniform4fv(loc('u_lights[0]'),array);
        gl.uniform1i(loc('u_count'),array.length/4);
      }
    };
  }

  function mipTexture(gl,image,srgb,repeat=false) {
    const tex=gl.createTexture(), target=gl.TEXTURE_2D;
    gl.bindTexture(target,tex);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT,1);
    const fmt=srgb?gl.SRGB8_ALPHA8:gl.RGBA8;
    if (image.data) gl.texImage2D(target,0,fmt,image.width,image.height,0,gl.RGBA,gl.UNSIGNED_BYTE,image.data);
    else gl.texImage2D(target,0,fmt,gl.RGBA,gl.UNSIGNED_BYTE,image);
    gl.texParameteri(target,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(target,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
    for (const axis of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])
      gl.texParameteri(target,axis,repeat?gl.REPEAT:gl.CLAMP_TO_EDGE);
    gl.generateMipmap(target);
    return tex;
  }

  // Map Blender's native accessor views directly into WebGL attributes.
  // WebGL requires separate storage for elements and vertex attributes.
  async function glb(gl,buffer,name,fast) {
    const d=new DataView(buffer), u32=i=>d.getUint32(i,true);
    if (d.byteLength<36 || d.byteLength>67108864 || u32(0)!==0x46546c67 || u32(4)!==2 || u32(8)!==d.byteLength ||
        u32(16)!==0x4e4f534a) throw Error(name+' has an invalid GLB header');
    const length=u32(12), start=28+length;
    if (start>d.byteLength || length%4 || d.byteLength%4 || length>262144 || u32(start-4)!==0x004e4942 ||
        start+u32(start-8)!==d.byteLength) throw Error('Invalid GLB chunks in '+name);
    const doc=JSON.parse(new TextDecoder().decode(new Uint8Array(buffer,20,length)));
    const primitive=doc.meshes[0].primitives[0], node=doc.nodes[0];
    const material=primitive.material===undefined?{}:doc.materials[primitive.material];
    const pbr=material.pbrMetallicRoughness||{};
    if (doc.asset.version!=='2.0' || (primitive.mode??4)!==4 || doc.nodes.length!==1 ||
        doc.meshes.length!==1 || doc.meshes[0].primitives.length!==1 || node.mesh!==0 ||
        ['matrix','translation','rotation','scale','skin'].some(key=>key in node) ||
        doc.extensionsRequired?.length || material.alphaMode==='BLEND')
      throw Error('Use a single applied, indexed triangle mesh for '+name);
    if (doc.buffers.length!==1 || 'uri' in doc.buffers[0] || !Number.isInteger(doc.buffers[0].byteLength) ||
        start+doc.buffers[0].byteLength>buffer.byteLength || start+doc.buffers[0].byteLength+3<buffer.byteLength)
      throw Error('Expected a single embedded buffer in '+name);
    function span(i) {
      const v=doc.bufferViews[i], at=v.byteOffset??0;
      if (v.buffer!==0 || !Number.isInteger(at) || !Number.isInteger(v.byteLength) || at<0 ||
          v.byteLength<=0 || at+v.byteLength>doc.buffers[0].byteLength)
        throw Error('Invalid embedded view in '+name);
      return new Uint8Array(buffer,start+at,v.byteLength);
    }
    const semantics=['POSITION','NORMAL','TEXCOORD_0','TANGENT','COLOR_0','_PART'];
    const streams=semantics.map(key=>doc.accessors[primitive.attributes[key]]);
    const index=doc.accessors[fast?(primitive.extras?.solsticeLowIndices??primitive.indices):primitive.indices];
    const widths={VEC2:2,VEC3:3,VEC4:4,SCALAR:1};
    function check(a,i) {
      const view=span(a.bufferView), width=widths[a.type];
      const bytes=({5121:1,5123:2,5125:4,5126:4})[a.componentType];
      const offset=a.byteOffset??0, stride=doc.bufferViews[a.bufferView].byteStride??bytes*width;
      const valid=i===-1?width===1 && !a.normalized && a.componentType!==5126 && stride===bytes && a.count%3===0:
        (i===2||i===4)?(i===2?width===2:width===3||width===4) &&
          (a.componentType===5126?!a.normalized:bytes<=2 && a.normalized):
          a.componentType===5126 && !a.normalized && width===[3,3,2,4,4,1][i];
      if (!valid || a.sparse || !bytes || !width || !Number.isInteger(a.count) || a.count<1 ||
          a.count>4194304 || (i!==-1 && a.count!==streams[0].count) || !Number.isInteger(offset) ||
          offset<0 || offset%bytes || !Number.isInteger(stride) || stride<width*bytes || stride%bytes ||
          stride>252 || offset+(a.count-1)*stride+width*bytes>view.length)
        throw Error('Invalid '+(semantics[i]||'indices')+' in '+name);
      if (i===-1) {
        const data=new DataView(view.buffer,view.byteOffset,view.length);
        const read=({1:'getUint8',2:'getUint16',4:'getUint32'})[bytes];
        for (let j=0;j<a.count;j++)
          if (data[read](offset+stride*j,true)>=streams[0].count) throw Error('Invalid index in '+name);
      }
    }
    if (streams.slice(0,4).some(a=>!a) || !index) throw Error('Missing geometry attributes in '+name);
    streams.forEach((a,i)=>{ if (a) check(a,i); });
    check(index,-1);
    const lo=streams[0].min,hi=streams[0].max;
    const centre=(lo[1]+hi[1])*.5;
    const radius=hypot(max(abs(lo[0]),abs(hi[0])),(hi[1]-lo[1])*.5,max(abs(lo[2]),abs(hi[2])))+.65;
    const vao=gl.createVertexArray();
    gl.bindVertexArray(vao);
    for (const [i,a] of streams.entries()) {
      if (!a) continue;
      gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
      gl.bufferData(gl.ARRAY_BUFFER,span(a.bufferView),gl.STATIC_DRAW);
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i,widths[a.type],a.componentType,!!a.normalized,
                             doc.bufferViews[a.bufferView].byteStride||0,a.byteOffset||0);
    }
    const instances=gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER,instances);
    for (let i=0;i<3;i++) {
      gl.enableVertexAttribArray(6+i);
      gl.vertexAttribPointer(6+i,4,gl.FLOAT,false,48,i*16);
      gl.vertexAttribDivisor(6+i,1);
    }
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,gl.createBuffer());
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,span(index.bufferView),gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    async function map(ref,srgb=false,normal=false) {
      if (!ref) {
        const fallback=new Uint8Array(normal?[128,128,255,255]:[255,255,255,255]);
        return mipTexture(gl,{width:1,height:1,data:fallback},srgb);
      }
      if (ref.texCoord) throw Error('Use UV0 for all textures in '+name);
      const image=doc.images[doc.textures[ref.index].source];
      if (!['image/png','image/jpeg'].includes(image.mimeType)) throw Error('Expected PNG or JPEG in '+name);
      const blob=new Blob([span(image.bufferView)],{type:image.mimeType});
      const bitmap=await createImageBitmap(blob,{colorSpaceConversion:'none',premultiplyAlpha:'none'});
      try {
        if (bitmap.width>4096 || bitmap.height>4096) throw Error('Texture exceeds 4096 pixels in '+name);
        return mipTexture(gl,bitmap,srgb);
      } finally { bitmap.close(); }
    }
    const [pigment,normal,orm]=await Promise.all([map(pbr.baseColorTexture,true),map(material.normalTexture,false,true),
                                                  map(pbr.metallicRoughnessTexture)]);
    const ao=material.occlusionTexture?.index===pbr.metallicRoughnessTexture?.index?orm:await map(material.occlusionTexture);
    const base=pbr.baseColorFactor || [1,1,1,1];
    const factors=[pbr.roughnessFactor??1,pbr.metallicFactor??1,
                   material.occlusionTexture?.strength??1,material.normalTexture?.scale??1];
    const cutoff=material.alphaMode==='MASK'?(material.alphaCutoff??.5)/max(base[3],1e-7):0;
    return {vao,index,instances,centre,radius,base:base.slice(0,3),factors,cutoff,textures:[pigment,normal,orm,ao],count:0,name};
  }

  function mesh(gl,vertices,indices=null) {
    const vao=gl.createVertexArray(), buf=gl.createBuffer();
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER,buf);
    gl.bufferData(gl.ARRAY_BUFFER,vertices,gl.STATIC_DRAW);
    for (let i=0;i<4;i++) {
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i,4,gl.FLOAT,false,64,i*16);
    }
    if (indices) {
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,gl.createBuffer());
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,indices,gl.STATIC_DRAW);
    }
    gl.bindVertexArray(null);
    let count=indices?indices.length:vertices.length/16;
    return {
      update(data) {
        count=data.length/16;
        gl.bindBuffer(gl.ARRAY_BUFFER,buf);
        gl.bufferData(gl.ARRAY_BUFFER,data,gl.DYNAMIC_DRAW);
      },
      draw() {
        if (!count) return;
        gl.bindVertexArray(vao);
        if (indices) gl.drawElements(gl.TRIANGLES,count,gl.UNSIGNED_INT,0);
        else gl.drawArrays(gl.TRIANGLES,0,count);
      }
    };
  }

  function gridIndices(cols,rows) {
    const indices=new Uint32Array(cols*rows*6);
    let at=0;
    for (let j=0;j<rows;j++) for (let i=0;i<cols;i++) {
      const a=j*(cols+1)+i, b=a+cols+1;
      indices[at++]=a; indices[at++]=b; indices[at++]=b+1;
      indices[at++]=a; indices[at++]=b+1; indices[at++]=a+1;
    }
    return indices;
  }

  function valley(gl,stone,grid) {
    const pitch=grid+3, h=new Float64Array(pitch*pitch);
    const v=new Float32Array((grid+1)**2*16);
    const pos=Float64Array.from({length:pitch},(_,i)=>{
      const t=(i-1)*2/grid-1;
      return t*(54+58*t*t);
    });
    for (let j=0;j<pitch;j++) for (let i=0;i<pitch;i++)
      h[j*pitch+i]=stone.terrain_height(pos[i],pos[j]);
    let k=0;
    for (let j=1;j<=grid+1;j++) for (let i=1;i<=grid+1;i++) {
      const x=pos[i], z=pos[j], id=j*pitch+i, y=h[id], dx=pos[i+1]-pos[i-1], dz=pos[j+1]-pos[j-1];
      const nx=(h[id-1]-h[id+1])/dx, nz=(h[id-pitch]-h[id+pitch])/dz, ny=1/sqrt(1+nx*nx+nz*nz);
      const hollow=clamp(((h[id-1]+h[id+1]-2*y)/dx+(h[id-pitch]+h[id+pitch]-2*y)/dz)*.58,0,.59);
      const rgb=Number(stone.terrain_color_at(x,z,y,ny));
      v[k++]=x; v[k++]=y; v[k++]=z; v[k++]=0;
      v[k++]=nx*ny; v[k++]=ny; v[k++]=nz*ny; v[k++]=(.68+.32*ny)*(1-hollow);
      v[k++]=(rgb>>16)/255; v[k++]=((rgb>>8)&255)/255; v[k++]=(rgb&255)/255; k+=5;
    }
    return mesh(gl,v,gridIndices(grid,grid));
  }

  function river(gl,stone) {
    const v=new Float32Array(193*27*16);
    for (let j=0;j<=26;j++) for (let i=0;i<=192;i++) {
      const x=-48+.5*i, z=stone.river_center_z(x)-8.45+j*.65;
      v.set([x,0,z,1,0,1,0,1,.03,.14,.22],16*(j*193+i));
    }
    return mesh(gl,v,gridIndices(192,26));
  }

  // Seamless triplanar relief field, using the kernel's deterministic hash.
  function mineral(gl,stone) {
    const h=new Float32Array(65536), texels=new Uint8ClampedArray(65536*4);
    const blend=(a,b,t)=>a+(b-a)*t;
    function octave(period,seed) {
      const values=Float32Array.from({length:period*period},(_,i)=>
        stone.hash2d(BigInt(i%period+seed),BigInt(floor(i/period))));
      return (x,y)=>{
        x*=period/256; y*=period/256;
        const i=floor(x), j=floor(y), a=(i+1)%period, p=j*period, q=((j+1)%period)*period;
        x-=i; y-=j; x=x*x*(3-2*x); y=y*y*(3-2*y);
        return blend(blend(values[p+i],values[p+a],x),blend(values[q+i],values[q+a],x),y);
      };
    }
    const a=octave(5,112), b=octave(12,431), c=octave(26,13), d=octave(63,751), e=octave(128,986);
    for (let j=0;j<256;j++) for (let i=0;i<256;i++) {
      const A=a(i,j), B=b(i,j), C=c(i,j), D=d(i,j), E=e(i,j);
      const edge=1-stone.smoothstepf(.007,.066,abs(.58*B+.32*C+.10*D-.5));
      h[j*256+i]=.36*A+.21*B+.21*C+.14*D+.13*E+.062*stone.hash2d(BigInt(i),BigInt(j))-.123*edge;
    }
    const sample=(i,j)=>h[((j&255)<<8)+(i&255)];
    for (let j=0;j<256;j++) for (let i=0;i<256;i++) {
      const l=sample(i-1,j),r=sample(i+1,j),u=sample(i,j-1),d=sample(i,j+1),m=sample(i,j);
      const k=4*(j*256+i);
      texels[k]=255*(.5+(l-r)*1.72);
      texels[k+1]=255*(.5+(u-d)*1.72);
      texels[k+2]=255*(.5+(m-.5)*1.56);
      texels[k+3]=255*(.5+(m-(l+r+u+d)*.25)*4.33);
    }
    return mipTexture(gl,{width:256,height:256,data:new Uint8Array(texels.buffer)},false,true);
  }

  const catalog=['','mammoth','stag','hunter','spruce','lodge','monolith','trilithon','boulder'];
  async function model(gl,name,useOffline,fast) {
    if (!useOffline && /^https?:$/.test(location.protocol)) {
      try {
        const r=await fetch('../assets/'+name+'.glb');
        if (r.ok) return await glb(gl,await r.arrayBuffer(),name,fast);
      } catch (err) { console.warn('Using local asset',name,err); }
    }
    return glb(gl,await inflate(solsticeOffline[name]),name,fast);
  }

  function checkTarget(gl,name) {
    const status=gl.checkFramebufferStatus(gl.FRAMEBUFFER);
    if (status!==gl.FRAMEBUFFER_COMPLETE) throw Error(name+' framebuffer incomplete ('+status+')');
  }

  function attachment(gl,width,height,format,depth=false,cube=false) {
    const tex=gl.createTexture(), type=cube?gl.TEXTURE_CUBE_MAP:gl.TEXTURE_2D;
    gl.bindTexture(type,tex);
    gl.texStorage2D(type,1,format,width,height);
    for (const wrap of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])
      gl.texParameteri(type,wrap,gl.CLAMP_TO_EDGE);
    if (cube) gl.texParameteri(type,gl.TEXTURE_WRAP_R,gl.CLAMP_TO_EDGE);
    for (const filter of [gl.TEXTURE_MIN_FILTER,gl.TEXTURE_MAG_FILTER])
      gl.texParameteri(type,filter,depth?gl.NEAREST:gl.LINEAR);
    gl.framebufferTexture2D(gl.FRAMEBUFFER,depth?gl.DEPTH_ATTACHMENT:gl.COLOR_ATTACHMENT0,
                            cube?gl.TEXTURE_CUBE_MAP_POSITIVE_X:gl.TEXTURE_2D,tex,0);
    return tex;
  }

  function shadowMap(gl,size,cube=false) {
    const fbo=gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
    const depth=attachment(gl,size,size,gl.DEPTH_COMPONENT24,true,cube);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    checkTarget(gl,'Shadow');
    return {fbo,depth,width:size,height:size};
  }

  function offscreen(gl,w,h,format,samples) {
    const textures=[], fbos=[], buffers=[];
    const target=(width,height)=>{
      const fbo=gl.createFramebuffer();
      fbos.push(fbo);
      gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);
      return {fbo,width,height};
    };
    const colour=(width,height,depth=false)=>{
      const t=target(width,height);
      textures.push(t.colour=attachment(gl,width,height,format));
      if (depth) textures.push(t.depth=attachment(gl,width,height,gl.DEPTH_COMPONENT24,true));
      checkTarget(gl,'Colour');
      return t;
    };
    const frame=target(w,h);
    for (const [point,fmt] of [[gl.COLOR_ATTACHMENT0,format],[gl.DEPTH_ATTACHMENT,gl.DEPTH_COMPONENT24]]) {
      const rb=gl.createRenderbuffer();
      buffers.push(rb);
      gl.bindRenderbuffer(gl.RENDERBUFFER,rb);
      if (samples>1) gl.renderbufferStorageMultisample(gl.RENDERBUFFER,samples,fmt,w,h);
      else gl.renderbufferStorage(gl.RENDERBUFFER,fmt,w,h);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER,point,gl.RENDERBUFFER,rb);
    }
    checkTarget(gl,'Multisample');
    const bw=max(1,w>>1), bh=max(1,h>>1);
    const scene=colour(w,h,true), mirror=colour(bw,bh,true);
    const air=colour(bw,bh), bloom=colour(bw,bh), scratch=colour(bw,bh);
    return {
      frame,scene,mirror,air,bloom,scratch,
      resolve() {
        gl.bindFramebuffer(gl.READ_FRAMEBUFFER,frame.fbo);
        gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER,scene.fbo);
        gl.blitFramebuffer(0,0,w,h,0,0,w,h,gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT,gl.NEAREST);
      },
      dispose() {
        textures.forEach(t=>gl.deleteTexture(t));
        fbos.forEach(t=>gl.deleteFramebuffer(t));
        buffers.forEach(t=>gl.deleteRenderbuffer(t));
      }
    };
  }

  function bind(gl,unit,tex,type=gl.TEXTURE_2D) {
    gl.activeTexture(gl.TEXTURE0+unit);
    gl.bindTexture(type,tex);
  }

  function target(gl,t,clear=0) {
    gl.bindFramebuffer(gl.FRAMEBUFFER,t.fbo);
    gl.viewport(0,0,t.width,t.height);
    if (clear) gl.clear(clear);
  }

  const orientations=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];
  const structureModels=[0,0,5,6,7,0];

  class Renderer {
    constructor(canvas,stone,options) {
      const gl=canvas.getContext('webgl2',{alpha:false,antialias:false,depth:false,powerPreference:'high-performance'});
      if (!gl) throw Error('WebGL 2 is unavailable. Enable hardware acceleration and reload.');
      this.gl=gl; this.canvas=canvas; this.stone=stone;
      const ext=gl.getExtension('WEBGL_debug_renderer_info');
      const software=ext && /llvmpipe|swiftshader|software/i.test(gl.getParameter(ext.UNMASKED_RENDERER_WEBGL));
      this.fast=options.quality==='fast' || (!options.quality && (software || matchMedia('(pointer:coarse)').matches));
      this.limit=options.pixels || (this.fast?720:1600);
      this.format=gl.getExtension('EXT_color_buffer_float')?gl.RGBA16F:gl.RGBA8;
      const counts=fmt=>gl.getInternalformatParameter(gl.RENDERBUFFER,fmt,gl.SAMPLES);
      const colour=counts(this.format),depth=counts(gl.DEPTH_COMPONENT24);
      this.samples=(!this.fast && colour.includes(4) && depth.includes(4))?4:1;
      this.empty=gl.createVertexArray();
      const s=solsticeKernel.shaders;
      const make=(vs,fs,name)=>program(gl,vs,fs,name,this.fast);
      this.sky=make(s.SCREEN_VS,s.COMMON_FS+s.SKY_FS,'Sky');
      this.surface=make(s.SCENE_VS,s.COMMON_FS+s.WORLD_FS,'Materials');
      this.grove=make(s.SCENE_VS,s.COMMON_FS+s.GROVE_FS,'Canopy');
      this.shadow=make(s.SCENE_VS,s.SHADOW_FS,'Shadows');
      this.air=make(s.SCREEN_VS,s.COMMON_FS+s.AIR_FS,'Atmosphere');
      this.drift=make(s.DRIFT_VS,s.DRIFT_FS,'Snow');
      this.bright=make(s.SCREEN_VS,s.BRIGHT_FS,'Bloom');
      this.blur=make(s.SCREEN_VS,s.BLUR_FS,'Blur');
      this.post=make(s.SCREEN_VS,s.COMMON_FS+s.POST_FS,'Resolve');
      this.key=shadowMap(gl,this.fast?1024:2048);
      this.local=[shadowMap(gl,this.fast?96:384,true),shadowMap(gl,this.fast?96:384,true)];
      this.resize();
    }

    async load(offline) {
      const gl=this.gl, k=solsticeKernel;
      const [layout,forest,rocks,props,hearth,models]=await Promise.all([
        inflate(k.layout),inflate(k.forest),inflate(k.rocks),unpackMesh(k.props),unpackMesh(k.hearth),
        Promise.all(catalog.map(name=>name?model(gl,name,offline,this.fast):null))
      ]);
      this.models=models;
      this.forest=new Float32Array(forest);
      this.rocks=new Float32Array(rocks);
      this.layout=[];
      const list=new Float32Array(layout);
      for (let i=0;i<list.length;i+=8) {
        const [kind,x,y,z,scale,yaw]=list.subarray(i,i+6);
        this.layout.push({kind,x,y,z,scale,yaw});
      }
      this.props=mesh(gl,props);
      this.hearth=hearth;
      this.campfires=mesh(gl,new Float32Array());
      this.planning=mesh(gl,new Float32Array());
      this.fire=mesh(gl,new Float32Array());
      this.tile=mineral(gl,this.stone);
      this.land=valley(gl,this.stone,this.fast?208:416);
      this.water=river(gl,this.stone);
      this.batches=catalog.map(()=>null);
      this.scratch=catalog.map(()=>new Float32Array());
      this.batches[4]=this.forest;
      this.batches[8]=this.rocks;
      gl.vertexAttrib4f(4,1,1,1,1);
      gl.vertexAttrib4f(5,0,0,0,1);
      this.validate('Loading models');
    }

    validate(label) {
      const gl=this.gl, error=gl.getError();
      if (error!==gl.NO_ERROR) throw Error(label+' (WebGL error '+error+')');
    }

    resize() {
      const c=this.canvas;
      const scale=min(window.devicePixelRatio||1,this.limit/max(c.clientWidth,c.clientHeight));
      const width=max(2,Math.round(c.clientWidth*scale));
      const height=max(2,Math.round(c.clientHeight*scale));
      if (this.hdr && c.width===width && c.height===height) return;
      if (this.hdr) this.hdr.dispose();
      c.width=width; c.height=height;
      this.hdr=offscreen(this.gl,width,height,this.format,this.samples);
      this.screen={fbo:null,width,height};
    }

    camera(camera,reflect=false) {
      return lens(camera,this.canvas.width/this.canvas.height,this.stone.terrain_height,reflect);
    }

    ground(camera,mx,my) {
      const l=this.camera(camera), h=this.stone.terrain_height;
      let d=vec(l.forward,l.right,(mx*2-1)*l.aspect*l.tangent);
      d=vec(d,l.up,(1-my*2)*l.tangent);
      const above=t=>{
        const [x,y,z]=vec(l.eye,d,t);
        return y>max(h(x,z),0);
      };
      for (let t=.32;t<85;t+=.32) if (!above(t)) {
        let a=t-.32, b=t;
        for (let i=0;i<8;i++) {
          const m=.5*(a+b);
          if (above(m)) a=m; else b=m;
        }
        const [x,,z]=vec(l.eye,d,b);
        return [x,z];
      }
      return [100,100];
    }

    // Each reflected or shadow camera has its own six clipping planes.
    // The temporary arrays live for the lifetime of the renderer.
    visible(vp,local=false) {
      const planes=[];
      for (let i=0;i<3;i++) for (const sign of [1,-1]) {
        const plane=[0,4,8,12].map(col=>vp[3+col]+sign*vp[i+col]);
        const length=hypot(plane[0],plane[1],plane[2]);
        if (length>1e-8) planes.push(plane.map(n=>n/length));
      }
      const gl=this.gl;
      for (let k=1;k<this.models.length;k++) {
        if (local && (k===4 || k===8)) continue;
        const m=this.models[k], src=this.batches[k];
        if (this.scratch[k].length<src.length) this.scratch[k]=new Float32Array(src.length);
        const dst=this.scratch[k];
        let count=0;
        instance: for (let i=0;i<src.length;i+=12) {
          const scale=src[i+3],x=src[i],y=src[i+1]+m.centre*scale,z=src[i+2],r=scale*m.radius;
          for (const p of planes) if (p[0]*x+p[1]*y+p[2]*z+p[3]<-r) continue instance;
          for (let j=0;j<12;j++) dst[count++]=src[i+j];
        }
        m.count=count/12;
        if (count) {
          gl.bindBuffer(gl.ARRAY_BUFFER,m.instances);
          gl.bufferData(gl.ARRAY_BUFFER,dst,gl.STREAM_DRAW,0,count);
        }
      }
    }

    prepare(s) {
      const height=this.stone.terrain_height, groups=catalog.map(()=>[]);
      const sun=norm([this.stone.sun_x(s.tod),this.stone.sun_y(s.tod),this.stone.sun_z(s.tod)]);
      const key=sun[1]<-.045?norm([-.675,.57,.428]):norm([sun[0],max(.067,sun[1]),sun[2]]);
      const ortho=[1/36,0,0,0,0,1/36,0,0,0,0,-2/171.6,0,0,0,-172.4/171.6,1];
      const lightVP=multiply(ortho,view(vec([-4,4,-4],key,86),key.map(n=>-n)));
      const day=this.stone.day_factor(s.tod), gas=[], lights=[];
      const flame=(x,y,z,r,h,seed,heat)=>{
        for (const uv of [0,1,3,0,3,2]) gas.push(x,y,z,5,0,1,0,1,r,h,seed,heat,uv&1,uv>>1,0,0);
      };
      const hearths=s.structures.filter(p=>p.kind===1);
      if (this.hearthCount!==hearths.length) {
        this.hearthCount=hearths.length;
        const v=new Float32Array(this.hearth.length*hearths.length);
        const origin=height(0,0);
        for (const [j,p] of hearths.entries()) {
          const a=v.subarray(j*this.hearth.length,(j+1)*this.hearth.length);
          a.set(this.hearth);
          for (let i=0;i<a.length;i+=16) {
            a[i]=p.x+a[i]*p.scale; a[i+1]=p.y+(a[i+1]-origin)*p.scale; a[i+2]=p.z+a[i+2]*p.scale;
          }
        }
        this.campfires.update(v);
      }
      for (const p of hearths) {
        const {x,y,z,scale:k}=p;
        const energy=(19+(1-day)*38)*clamp(s.fuel/80,.25,1.26)*this.stone.hearth_flicker(s.time,x)*k;
        if (lights.length<24) lights.push(x,y+k*1.16,z,energy);
        flame(x,y+.101*k,z,1.12*k,(1.34+1.055*clamp(s.fuel/100,.3,1))*k,x,1);
      }
      const structures=s.plan?s.structures.concat(s.plan):s.structures;
      for (const p of structures) {
        const model=structureModels[p.kind];
        if (!model) continue;
        const {x,y,z,scale:k,yaw}=p, a=cos(yaw), b=sin(yaw);
        groups[model].push(x,y-.036,z,k,a,b,x*3.1,z,p===s.plan?(s.blocked?-1:1):0,0,0,0);
        if (p.kind===4 && p!==s.plan) for (const side of [-1,1]) {
          const dx=side*2.54*k,dz=1.14*k, bx=x+dx*a+dz*b, bz=z+dz*a-dx*b;
          flame(bx,y+.498*k,bz,.537*k,1.42*k,bx,.94);
          if (lights.length<32) lights.push(bx,y+1.27*k,bz,(9+21*(1-day))*(1+.135*sin(s.time*10.5+bx)));
        }
      }
      for (const actor of s.actors) {
        const {kind,x,z,scale:k,yaw,phase,variant}=actor, a=cos(yaw), b=sin(yaw);
        const y=height(x,z)-(kind===3?0:.017);
        const foot=(dx,dz)=>clamp((height(x+(dx*a+dz*b)*k,z+(dz*a-dx*b)*k)-y)/k,-.48,.48);
        const r=kind===1?.54:kind===2?.196:.11;
        const f=kind===1?.87:kind===2?.495:0, back=kind===1?-.97:-.415;
        const stride=sin(phase)*(kind===1?.24:kind===2?.17:.254);
        groups[kind].push(x,y,z,k,a,b,phase,variant,foot(-r,f+stride),foot(r,f-stride),
                          kind===3?0:foot(-r,back-stride),kind===3?0:foot(r,back+stride));
        if (day<.45 && kind===3 && variant===1) {
          const forward=.51+.033*sin(phase);
          flame(x+(.38*a+forward*b)*k,y+(2.183+.047*abs(sin(phase)))*k,z+(forward*a-.38*b)*k,.178,.552,phase,.827);
        }
      }
      for (const i of [1,2,3,5,6,7]) this.batches[i]=groups[i];
      this.fire.update(new Float32Array(gas));
      this.updatePlan(s);
      this.env={key,sun,lightVP,day,time:s.time,lights:new Float32Array(lights)};
    }

    updatePlan(s) {
      const p=s.plan;
      this.hasPlan=!!p;
      if (!p) return;
      const radius=this.stone.build_radius(BigInt(p.kind)), data=[];
      const rgb=s.blocked?[.95,.22,.42]:[.23,.93,.42];
      for (let j=0;j<48;j++) for (const corner of [0,1,2,2,1,3]) {
        const a=j*.130899694+(corner>>1)*.109, r=radius+(corner&1?-.033:.033);
        const x=p.x+cos(a)*r, z=p.z+sin(a)*r;
        data.push(x,max(.025,this.stone.terrain_height(x,z))+.058,z,9,0,1,0,1,...rgb,1.68,0,0,0,0);
      }
      this.planning.update(new Float32Array(data));
    }

    uniforms(p,lens,t) {
      const {sun,key,lightVP,day,time}=this.env;
      p.use();
      p.mat('u_vp',lens.vp); p.mat('u_light_vp',lightVP);
      p.xyz('u_sun',sun); p.xyz('u_key',key);
      for (const name of ['eye','forward','right','up']) p.xyz('u_'+name,lens[name]);
      p.f('u_time',time); p.f('u_day',day);
      p.f('u_aspect',lens.aspect); p.f('u_lens',lens.tangent);
      p.pair('u_viewport',t.width,t.height);
      p.i('u_shadow',4); p.i('u_depth',9);
    }

    drawModel(p,kind,depth) {
      const m=this.models[kind], gl=this.gl;
      if (!m.count) return;
      p.i('u_kind',kind); p.f('u_cutoff',m.cutoff);
      if (!depth) { p.xyz('u_base',m.base); p.four('u_factors',m.factors); }
      gl.bindVertexArray(m.vao);
      for (let i=0;i<(depth?1:4);i++) bind(gl,i,m.textures[i]);
      gl.drawElementsInstanced(gl.TRIANGLES,m.index.count,m.index.componentType,m.index.byteOffset||0,m.count);
    }

    scene(p,pass) {
      const depth=pass===1 || pass===3;
      p.i('u_pass',pass); p.i('u_kind',0); p.f('u_cutoff',0);
      if (pass!==3) {
        this.land.draw();
        this.props.draw();
      }
      this.campfires.draw();
      if (!pass && this.hasPlan) this.planning.draw();
      for (const k of [1,2,3,5,6,7]) this.drawModel(p,k,depth);
      if (pass!==3) this.drawModel(p,8,depth);
      if (pass===1) this.drawModel(p,4,true);
      p.i('u_kind',0); p.f('u_cutoff',0);
    }

    shadows() {
      const gl=this.gl, p=this.shadow, env=this.env;
      gl.enable(gl.DEPTH_TEST);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
      gl.depthFunc(gl.LESS);
      target(gl,this.key,gl.DEPTH_BUFFER_BIT);
      p.use(); p.mat('u_vp',env.lightVP); p.f('u_time',env.time); p.i('u_pigment',0);
      this.visible(env.lightVP);
      this.scene(p,1);
      if (this.fast) return;
      const proj=perspective(Math.PI/2,1,.065,22);
      for (const [i,cube] of this.local.entries()) {
        const eye=env.lights.subarray(i*4,i*4+3);
        target(gl,cube);
        p.xyz('u_centre',eye);
        for (const [face,dir] of orientations.entries()) {
          gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_CUBE_MAP_POSITIVE_X+face,cube.depth,0);
          gl.clear(gl.DEPTH_BUFFER_BIT);
          const up=dir[1]?[0,0,dir[1]]:[0,-1,0];
          const vp=multiply(proj,view(eye,dir,up));
          this.visible(vp,true);
          p.mat('u_vp',vp);
          this.scene(p,3);
        }
      }
    }

    triangle() {
      const gl=this.gl;
      gl.bindVertexArray(this.empty);
      gl.drawArrays(gl.TRIANGLES,0,3);
    }

    opaque(l,t,pass) {
      const gl=this.gl, p=this.surface;
      target(gl,t,gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
      gl.disable(gl.DEPTH_TEST);
      this.uniforms(this.sky,l,t);
      this.triangle();
      gl.enable(gl.DEPTH_TEST);
      this.uniforms(p,l,t);
      p.lights(this.env.lights);
      const units=['pigment','normal','orm','ao','shadow','fire0','fire1','mirror','bed','depth','grain'];
      units.forEach((name,i)=>p.i('u_'+name,i));
      bind(gl,4,this.key.depth);
      bind(gl,5,this.local[0].depth,gl.TEXTURE_CUBE_MAP);
      bind(gl,6,this.local[1].depth,gl.TEXTURE_CUBE_MAP);
      for (const i of [7,8,9,10]) bind(gl,i,this.tile);
      const coverage=pass===0 && this.samples>1;
      if (coverage) gl.enable(gl.SAMPLE_ALPHA_TO_COVERAGE);
      p.i('u_coverage',Number(coverage));
      this.visible(l.vp);
      this.scene(p,pass);
      const trees=this.grove;
      this.uniforms(trees,l,t);
      trees.i('u_pass',pass); trees.i('u_pigment',0); trees.i('u_normal',1); trees.i('u_orm',2);
      trees.i('u_coverage',Number(coverage));
      this.drawModel(trees,4,false);
      if (coverage) gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE);
      p.use();
      gl.enable(gl.BLEND);
      gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
      gl.depthMask(false);
      this.fire.draw();
      gl.depthMask(true);
      gl.disable(gl.BLEND);
    }

    composite(l) {
      const gl=this.gl, {air,scene,bloom,scratch,frame}=this.hdr;
      gl.disable(gl.DEPTH_TEST);
      target(gl,air);
      this.uniforms(this.air,l,frame);
      bind(gl,9,scene.depth); bind(gl,4,this.key.depth);
      this.triangle();
      target(gl,bloom);
      this.bright.use(); this.bright.i('u_scene',0);
      bind(gl,0,scene.colour);
      this.triangle();
      this.blur.use(); this.blur.i('u_scene',0);
      for (const radius of [1,2.43,4.16]) {
        target(gl,scratch);
        bind(gl,0,bloom.colour);
        this.blur.pair('u_dir',radius/bloom.width,0);
        this.triangle();
        target(gl,bloom);
        bind(gl,0,scratch.colour);
        this.blur.pair('u_dir',0,radius/bloom.height);
        this.triangle();
      }
      target(gl,this.screen);
      this.uniforms(this.post,l,frame);
      this.post.i('u_scene',0); this.post.i('u_bloom',1); this.post.i('u_air',2);
      bind(gl,0,scene.colour); bind(gl,1,bloom.colour); bind(gl,2,air.colour);
      this.triangle();
    }

    render(state,camera) {
      this.resize();
      this.prepare(state);
      const gl=this.gl, h=this.hdr, l=this.camera(camera);
      this.shadows();
      this.opaque(this.camera(camera,true),h.mirror,2);
      this.opaque(l,h.frame,0);
      // Snapshot only the opaque bed. The water shader never reads its own attachments.
      h.resolve();
      target(gl,h.frame);
      bind(gl,7,h.mirror.colour); bind(gl,8,h.scene.colour); bind(gl,9,h.scene.depth);
      this.water.draw();
      gl.enable(gl.BLEND);
      gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
      gl.depthMask(false);
      this.uniforms(this.drift,l,h.frame);
      this.drift.lights(this.env.lights);
      gl.bindVertexArray(this.empty);
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP,0,4,1230);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
      h.resolve();
      this.composite(l);
    }
  }
  return Renderer;
})();

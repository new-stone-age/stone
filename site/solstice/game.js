/* DOM, input and WebGL host for the zero-import Stone simulation. */
'use strict';

(async () => {
  const $=id=>document.getElementById(id);
  const canvas=$('valley'), args=new URLSearchParams(location.search);
  const {sin,cos,atan2,hypot,max,min,abs}=Math;
  const clamp=(v,a,b)=>max(a,min(b,v));
  const num=(key,value,lo,hi)=>args.has(key) && Number.isFinite(+args.get(key))?
    clamp(+args.get(key),lo,hi):value;
  const phase=text=>{ $('phase').textContent=text; };
  function fail(e) {
    $('hud').hidden=true; $('loading').hidden=false;
    phase(e.message || String(e));
    document.body.dataset.ready='error';
    console.error(e);
  }
  window.addEventListener('error',e=>fail(e.error || e.message));
  window.addEventListener('unhandledrejection',e=>fail(e.reason));
  canvas.addEventListener('webglcontextlost',e=>{
    e.preventDefault();
    fail(Error('Graphics context lost. Waiting for the browser to restore it…'));
  });
  canvas.addEventListener('webglcontextrestored',()=>location.reload());

  phase('Opening the Stone simulation…');
  const binary=Uint8Array.from(atob(solsticeKernel.wasm),c=>c.charCodeAt(0));
  const {instance}=await WebAssembly.instantiate(binary,{});
  const stone=instance.exports, height=stone.terrain_height;
  const renderer=new SolsticeRenderer(canvas,stone,{quality:args.get('quality'),pixels:num('width',0,384,2560)});
  phase('Unpacking the Blender models…');
  await renderer.load(args.has('offline'));

  const s={
    time:.72,tod:num('time',.736,0,.999),day:1,paused:args.has('paused'),era:1,
    wood:42,stone:36,flint:28,food:55,fuel:88,warmth:92,kin:8,
    structures:renderer.layout,actors:[],arrivals:[],plan:null,blocked:''
  };
  const eras=['Paleolithic camp','Flint knappers','Sacred hearth','Megalithic henge'];
  const names=['','Hearth','Hide lodge','Standing stone','Solstice gate'];
  const lines=['','Beyond the valley','Find dry ground','Too close to water','Find level ground'];
  const shots=['valley','river','camp','mammoth','sanctuary'];
  let which=max(0,shots.indexOf(args.get('shot')));
  let hidden=args.has('no-hud'), photo=false, dirty=true, toastUntil=0;
  let cursor=[.5,.78], night=stone.day_factor(s.tod)<.35?1:0;
  const keys=new Set(), pointers=new Map();

  function skyName() {
    return s.tod<.20 || s.tod>=.86?'Aurora night':s.tod<.34?'Solstice dawn':s.tod<.68?'High day':'Ember dusk';
  }
  function say(text) {
    $('message').textContent=text;
    toastUntil=performance.now()+3200;
    dirty=true;
  }
  function count(kind) { return s.structures.filter(p=>p.kind===kind).length; }
  function progress() {
    const h=count(1), l=count(2), m=count(3)+count(4);
    s.era=max(s.era,Number(stone.compute_era(BigInt(h),BigInt(l),BigInt(m),BigInt(s.flint))));
    $('era').textContent=eras[s.era]+' · '+l+' lodges · '+h+' hearths · '+m+' stones';
  }
  // Actors pursue the continuous paths from the WASM kernel. Test the
  // actual placed structures each tick, including newly built lodges.
  const poses=new Map();
  function radius(kind,scale) { return kind===3?.28:scale*(kind===1?1.06:.48); }
  function walkable(x,z,r) {
    if (!stone.trail_ground(x,z,r)) return false;
    for (const b of s.structures) {
      if (stone.obstacle_margin(BigInt(b.kind),x-b.x,z-b.z,b.scale,b.yaw,r)<0) return false;
    }
    return true;
  }
  function animate(dt) {
    const day=stone.day_factor(s.tod);
    if (dt>0) {
      const previous=s.time;
      s.time+=dt;
      s.tod+=dt*.0022;
      if (s.tod>=1) { s.tod-=1; s.day++; }
      s.fuel=stone.next_fuel(s.fuel,day,dt);
      s.warmth=stone.next_warmth(s.warmth,s.fuel,day,dt);
      night+=((day<.35?1:0)-night)*min(1,dt*.87);
      if (Math.floor(previous/8)!==Math.floor(s.time/8)) {
        const crews=Math.floor(s.kin/4);
        s.wood+=crews*2; s.flint+=crews; s.stone+=3*crews; s.food+=2*crews;
        s.fuel=min(100,s.fuel+3.5*crews);
        progress();
      }
    }
    s.actors.length=0;
    const indices=[0,0,0,0];
    function follow(kind,k,variant,path,rate,offset=0) {
      const key=kind*32+indices[kind]++, old=poses.get(key), r=radius(kind,k);
      const [tx,tz]=path(s.time), [u,v]=path(s.time+.065);
      let x=tx,z=tz,yaw=atan2(u-tx,v-tz);
      if (old) {
        x=old.x; z=old.z;
        const dx=tx-x, dz=tz-z, distance=hypot(dx,dz);
        const step=min(distance,dt*(kind===1?1.24:2.65));
        if (step>0) {
          const heading=atan2(dx,dz), side=sin(old.yaw-heading)<0?-1:1;
          for (let i=0;i<9;i++) {
            const angle=heading+Math.ceil(i/2)*(i%2?.45:-.45)*side;
            const px=x+step*sin(angle), pz=z+step*cos(angle);
            if (walkable(px,pz,r)) {
              x=px; z=pz;
              if (i || distance>step+.01) yaw=angle;
              break;
            }
          }
        }
        const turn=yaw-old.yaw;
        yaw=old.yaw+atan2(sin(turn),cos(turn))*min(1,dt*(kind===1?4.8:9));
      } else if (!walkable(x,z,r)) {
        for (let i=1;i<=96;i++) {
          const a=i*2.39996323, d=.83*Math.sqrt(i);
          const px=tx+d*sin(a), pz=tz+d*cos(a);
          if (walkable(px,pz,r)) { x=px; z=pz; break; }
        }
      }
      const actor={kind,x,z,scale:k,yaw,phase:s.time*rate+offset,variant};
      poses.set(key,actor);
      s.actors.push(actor);
    }
    for (let i=0;i<4;i++) {
      const id=BigInt(i);
      follow(1,[1.19,.94,1.08,1.1][i],i*.31,t=>[stone.mammoth_x(id,t),stone.mammoth_z(id,t)],3.2,i*1.53);
    }
    for (const [i,a] of s.arrivals.entries()) {
      follow(1,1.19,.33+i*.09,t=>[a.x+2.2*sin((t-a.t)*.23),a.z+.73*cos((t-a.t)*.23)],3.2,i);
    }
    for (const [i,[x,z,k]] of [[10.53,1.16,1.12],[-6.5,21.8,1],[3.95,-13.5,1.08],[-15.68,-.5,1.02]].entries()) {
      follow(2,k,i*.2,t=>[x+1.45*sin(i+t*.36),z+1.57*cos(i+t*.36)],5.25,i);
    }
    for (let i=0;i<s.kin;i++) {
      const id=BigInt(i), offset=i<8?0:(i-7)*.928;
      follow(3,.942+.047*(i%4),i%4,t=>{
        const pos=fn=>fn(id,t+offset,0n)*(1-night)+fn(id,t+offset,1n)*night;
        return [pos(stone.villager_x),pos(stone.villager_z)];
      },7.2,i*1.1);
    }
  }

  function viewpoint(name) {
    let params=[-3.14,5.52,-2.95,.689,-.021,23.5,.856];
    if (name==='river') params=(s.tod<.2 || s.tod>=.86)?
      [-2.35,6.2,-.65,.324,-.105,28.8,.901]:[-2.35,5,-.65,.31,.004,29.1,.811];
    if (name==='camp') params=[-.52,3.86,-.77,.67,-.063,12.8,.975];
    if (name==='sanctuary') params=[-13.5,8.29,-13.5,.719,-.152,16.3,.891];
    if (name==='mammoth') {
      const b=s.actors[0];
      params=[b.x+.92,height(b.x,b.z)+2.61,b.z,.84,-.07,11.5,.65];
    }
    const [x,y,z,yaw,pitch,dist,fov]=params;
    return {x,y,z,yaw,pitch,dist,fov,walk:false};
  }
  animate(0);
  progress();
  let desired=viewpoint(shots[which]), current={...desired}, home;
  function selectShot(n) {
    which=n;
    desired=viewpoint(shots[n]);
    dirty=true;
  }
  function shift(right,forward) {
    if (!right && !forward) return;
    const c=desired, sy=sin(c.yaw), cz=cos(c.yaw), before=height(c.x,c.z);
    c.x=clamp(c.x+cz*right-sy*forward,-41,41);
    c.z=clamp(c.z-sy*right-cz*forward,-41,41);
    c.y=clamp(c.y+height(c.x,c.z)-before,.45,41);
    dirty=true;
  }
  function zoom(ratio) {
    if (desired.walk) desired.fov=clamp(desired.fov*ratio,.38,1.42);
    else desired.dist=clamp(desired.dist*ratio,1.4,78);
    dirty=true;
  }
  function drive(dt) {
    const held=(a,b)=>Number(keys.has(a)||keys.has(b));
    const jump=(desired.walk?5.37:clamp(desired.dist*.64,2.4,21))*dt;
    shift((held('d','arrowright')-held('a','arrowleft'))*jump,
          (held('w','arrowup')-held('s','arrowdown'))*jump);
    const magnify=held('q','-')-held('e','=');
    if (magnify) zoom(1+magnify*dt);
    if (s.plan) s.plan.yaw+=dt*2.53*(Number(keys.has(']'))-Number(keys.has('[')));
    if (current.walk!==desired.walk) current={...desired};
    const gain=1-1/(1+dt*(14.4+dt*121));
    let moving=false;
    for (const prop of ['x','y','z','yaw','pitch','dist','fov']) {
      let d=desired[prop]-current[prop];
      if (prop==='yaw') d=atan2(sin(d),cos(d));
      if (abs(d)>.00003) moving=true;
      current[prop]+=d*gain;
    }
    return moving;
  }

  function validate(p) {
    const k=BigInt(p.kind), r=stone.build_radius(k);
    const ground=Number(stone.ground_status(k,p.x,p.z));
    if (ground) return lines[ground];
    for (const q of s.structures) {
      if (hypot(q.x-p.x,q.z-p.z)<r+stone.build_radius(BigInt(q.kind))+.28) return 'Site occupied';
    }
    for (let i=0;i<renderer.forest.length;i+=12) {
      if (hypot(renderer.forest[i]-p.x,renderer.forest[i+2]-p.z)<r+.36) return 'Tree in the way';
    }
    for (let i=0;i<renderer.rocks.length;i+=12) {
      if (hypot(renderer.rocks[i]-p.x,renderer.rocks[i+2]-p.z)<r+.73*renderer.rocks[i+3]) return 'Rock in the way';
    }
    for (const a of s.actors) {
      if (hypot(a.x-p.x,a.z-p.z)<r+radius(a.kind,a.scale)) {
        return a.kind===3?'Wait for the tribe':'Wait for the herd';
      }
    }
    if (Object.entries(p.price).some(([key,n])=>s[key]<n)) return 'Gather more materials';
    return '';
  }
  function preview() {
    if (!s.plan) return;
    const [x,z]=renderer.ground(current,...cursor);
    Object.assign(s.plan,{x,z,y:height(x,z)});
    s.blocked=validate(s.plan);
  }
  function choose(kind) {
    if (s.plan?.kind===kind) { commit(); return; }
    const k=BigInt(kind), price={
      wood:Number(stone.wood_cost(k)),flint:Number(stone.flint_cost(k)),stone:Number(stone.stone_cost(k))
    };
    s.plan={kind,scale:stone.build_scale(k),yaw:current.yaw,price};
    if (cursor[1]>.88 || cursor[1]<.44) cursor=[.5,.78];
    preview();
    hidden=false; $('guide').hidden=true;
    $('cost').textContent=names[kind]+' · '+Object.entries(price).filter(([,v])=>v).map(([n,v])=>v+' '+n).join(' · ');
  }
  function commit() {
    if (!s.plan) return;
    preview();
    if (s.blocked) return;
    const p=s.plan;
    for (const [resource,n] of Object.entries(p.price)) s[resource]-=n;
    if (p.kind===1) s.fuel=min(100,s.fuel+18);
    if (p.kind===2) s.kin=min(20,s.kin+2);
    s.structures.push(p);
    s.plan=null;
    progress();
    say(names[p.kind]+' built');
  }
  function callHerd() {
    if (s.arrivals.length>=6) return say('The herd is full');
    for (let i=0;i<24;i++) {
      const a=i*2.39996+s.arrivals.length;
      const x=clamp(desired.x+cos(a)*14,-29,29), z=clamp(desired.z+sin(a)*14,-29,29);
      if (height(x,z)<.5 || height(x-2.5,z)<.5 || height(x+2.5,z)<.5 || height(x,z)>7) continue;
      if (!walkable(x,z,1.3) || s.structures.some(p=>hypot(p.x-x,p.z-z)<5)) continue;
      if (s.actors.some(p=>hypot(p.x-x,p.z-z)<radius(p.kind,p.scale)+1.3)) continue;
      s.arrivals.push({x,z,t:s.time});
      s.food+=12;
      return say('A mammoth joins the herd · +12 food');
    }
    say('Move closer to the valley');
  }
  function hud() {
    $('hud').hidden=hidden;
    if (hidden) return;
    $('clock').textContent='Day '+s.day+' · '+(s.paused?'Paused':skyName());
    $('pause').textContent=s.paused?'Resume':'Pause';
    for (const name of ['wood','flint','stone','food','fuel','warmth','kin'])
      $(name).textContent=String(Math.floor(s[name]));
    for (const tag of ['fuel','warmth']) $(tag+'Bar').style.transform='scaleX('+s[tag]/100+')';
    $('message').hidden=!!s.plan || performance.now()>toastUntil;
    $('order').hidden=!s.plan;
    canvas.classList.toggle('planning',!!s.plan);
    if (s.plan) {
      $('commit').disabled=!!s.blocked;
      $('placement').textContent=s.blocked || 'Ready to build';
      $('placement').classList.toggle('blocked',!!s.blocked);
    }
    for (const b of document.querySelectorAll('nav [data-key]'))
      b.classList.toggle('active',!!s.plan && b.dataset.key===String(s.plan.kind));
  }
  function action(key,tap=false) {
    dirty=true;
    if (key>='1' && key<='4' && key.length===1) choose(+key);
    else if (key==='5') {
      if (s.wood<4) return say('Gather 4 wood to stoke a hearth');
      s.wood-=4;
      s.fuel=min(100,s.fuel+35);
      s.warmth=min(100,s.warmth+22);
      say('Hearths stoked');
    } else if (key==='6') callHerd();
    else if (key==='enter') commit();
    else if (key==='escape') {
      if (!$('guide').hidden) $('guide').hidden=true;
      else if (s.plan) { s.plan=null; toastUntil=0; }
      else hidden=false;
    } else if (key==='b') { hidden=false; $('guide').hidden=!$('guide').hidden; }
    else if (key==='t') {
      s.tod=s.tod<.2 || s.tod>=.86?.269:s.tod<.34?.431:s.tod<.68?.736:.94;
      say(skyName());
    } else if (key===' ') s.paused=!s.paused;
    else if (key==='h') { hidden=!hidden; $('guide').hidden=true; }
    else if (key==='p') photo=true;
    else if (key==='c') selectShot((which+1)%shots.length);
    else if (key==='r') selectShot(0);
    else if (key==='f') {
      if (desired.walk) desired=home;
      else {
        home={...desired};
        desired={x:2.95,y:3,z:7.54,yaw:.51,pitch:-.055,fov:.94,dist:0,walk:true};
      }
    } else if (s.plan && tap && (key==='[' || key===']')) s.plan.yaw+=(key==='['?-1:1)*Math.PI/12;
    hud();
  }

  for (const button of document.querySelectorAll('[data-key]')) button.addEventListener('click',()=>{
    action(button.dataset.key,true);
    canvas.focus({preventScroll:true});
  });
  window.addEventListener('keydown',e=>{
    const key=e.key.toLowerCase();
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    if (e.target instanceof HTMLButtonElement && (key===' '||key==='enter')) return;
    if (key===' ' || key.startsWith('arrow')) e.preventDefault();
    keys.add(key);
    if (!e.repeat) action(key);
  });
  window.addEventListener('keyup',e=>keys.delete(e.key.toLowerCase()));
  window.addEventListener('blur',()=>{keys.clear();pointers.clear();});
  window.addEventListener('resize',()=>{dirty=true;});
  canvas.addEventListener('contextmenu',e=>e.preventDefault());
  canvas.addEventListener('wheel',e=>{
    e.preventDefault();
    zoom(Math.exp(clamp(e.deltaY*.0011,-.31,.31)));
  },{passive:false});
  function point(e) { cursor=[e.clientX/canvas.clientWidth,e.clientY/canvas.clientHeight]; }
  canvas.addEventListener('pointerdown',e=>{
    point(e); canvas.focus(); canvas.setPointerCapture(e.pointerId);
    pointers.set(e.pointerId,{x:e.clientX,y:e.clientY,button:e.button,distance:0});
    dirty=true;
  });
  canvas.addEventListener('pointermove',e=>{
    const p=pointers.get(e.pointerId);
    point(e);
    if (s.plan) dirty=true;
    if (!p) return;
    const dx=e.clientX-p.x, dy=e.clientY-p.y;
    p.distance+=hypot(dx,dy);
    if (pointers.size===2) {
      const q=[...pointers.values()].find(o=>o!==p);
      q.distance=p.distance=20;
      const before=hypot(p.x-q.x,p.y-q.y), after=hypot(e.clientX-q.x,e.clientY-q.y);
      if (before>4 && after>4) zoom(before/after);
    } else if (p.button===2) shift(-dx*desired.dist*.00142,dy*desired.dist*.00142);
    else if (!s.plan) {
      desired.yaw-=dx*.0054;
      desired.pitch=clamp(desired.pitch+dy*.0048,desired.walk?-1.12:-.39,desired.walk?1.05:1.47);
    }
    p.x=e.clientX; p.y=e.clientY; dirty=true;
  });
  canvas.addEventListener('pointerup',e=>{
    const p=pointers.get(e.pointerId);
    pointers.delete(e.pointerId);
    if (!p || p.distance>5 || p.button!==0) return;
    if (hidden) action('h');
    else if (s.plan && e.pointerType!=='touch') { point(e); action('enter'); }
  });
  canvas.addEventListener('pointercancel',e=>pointers.delete(e.pointerId));

  let first=true, last=performance.now();
  phase('Lighting the valley…');
  function frame(now) {
    const dt=clamp((now-last)*.001,.0001,.08);
    last=now;
    const moving=drive(dt);
    if (!s.paused || first || dirty || moving || keys.size || photo) {
      animate(s.paused||first?0:dt);
      preview();
      renderer.render(s,current);
      dirty=false;
      if (first) {
        renderer.validate('First frame');
        $('loading').hidden=true;
        document.body.dataset.ready='true';
        document.body.dataset.quality=renderer.fast?'fast':'full';
        first=false;
      }
      if (photo) {
        photo=false;
        canvas.toBlob(blob=>{
          if (!blob) return say('Could not save photo');
          const a=document.createElement('a');
          a.href=URL.createObjectURL(blob);
          a.download='solstice-'+shots[which]+'.png';
          a.click();
          setTimeout(()=>URL.revokeObjectURL(a.href),3000);
        });
      }
      hud();
    } else if (!$('message').hidden && now>toastUntil) $('message').hidden=true;
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
})().catch(e=>{
  document.body.dataset.ready='error';
  document.getElementById('phase').textContent=e.message || String(e);
  console.error(e);
});

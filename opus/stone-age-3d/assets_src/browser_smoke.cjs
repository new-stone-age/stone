/* Optional Playwright check. Uses local files for both file and HTTPS URLs.
 * No server, remote assets or access to the user's browser profile required. */
'use strict';

const {chromium}=require('playwright-core');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const root=path.join(__dirname,'..');
const temp=path.join(root,'out','work');
const screenshots=process.argv.includes('--screenshots');
const failures=[];
const view={width:1280,height:720};
const origin='https://solstice.invalid';

async function inspect(page,name) {
  assert.equal(await page.evaluate(()=>document.getElementById('valley').getContext('webgl2').getError()),0);
  if (screenshots) {
    fs.mkdirSync(temp,{recursive:true});
    await page.screenshot({path:path.join(temp,'browser-'+name+'.png')});
  }
}

async function start(browser,offline) {
  const page=await browser.newPage({viewport:view,offline});
  const requests=[];
  // Observe the browser's actual GPU uploads. A failed network load could
  // otherwise give a plausible frame by silently using the compact mip.
  await page.addInitScript(()=>{
    window.uploadedMaps=[];
    window.submitted=new Set();
    const proto=WebGL2RenderingContext.prototype;
    const tex=proto.texImage2D, draw=proto.drawElementsInstanced;
    proto.texImage2D=function(...args) {
      const image=args[5];
      if (image instanceof ImageBitmap) window.uploadedMaps.push([image.width,image.height]);
      return tex.apply(this,args);
    };
    proto.drawElementsInstanced=function(...args) {
      window.submitted.add(args[1]);
      return draw.apply(this,args);
    };
  });
  page.on('request',request=>requests.push(request.url()));
  page.on('pageerror',e=>failures.push(e.message));
  page.on('console',msg=>{ if (msg.type()==='error') failures.push(msg.text()); });
  page.setDefaultTimeout(90000);
  if (!offline) {
    await page.route('**/*',route=>{
      const url=new URL(route.request().url());
      if (url.origin!==origin || !/^\/(web|assets)\/[a-z0-9_]+\.(html|css|js|glb)$/.test(url.pathname))
        return route.abort();
      return route.fulfill({path:path.join(root,url.pathname)});
    });
  }
  const base=offline?pathToFileURL(path.join(root,'web/index.html')).href:origin+'/web/index.html';
  const query=offline?'quality=fast&width=650&shot=river&time=.94':'quality=full&width=1120&shot=mammoth&time=.355&no-hud';
  await page.goto(base+'?paused&'+query);
  await page.waitForFunction(()=>document.body.dataset.ready);
  assert.equal(await page.locator('body').getAttribute('data-ready'),'true',
               failures.join('\n')+' '+await page.locator('#phase').innerText());
  assert.equal(await page.locator('body').getAttribute('data-quality'),offline?'fast':'full');
  if (offline) assert(requests.every(u=>u.startsWith('file:///')));
  else {
    assert.equal(requests.filter(u=>u.endsWith('.glb')).length,8);
    assert(requests.every(u=>u.startsWith(origin+'/')));
  }
  const gpu=await page.evaluate(()=>({sizes:window.uploadedMaps,counts:[...window.submitted]}));
  assert.equal(gpu.sizes.length,24);
  assert.equal(gpu.sizes.filter(([w,h])=>w===(offline?192:768) && h===(offline?128:512)).length,3);
  assert(gpu.counts.includes(3*(offline?482:3142)),'Spruce detail level');
  assert(gpu.counts.includes(3*(offline?96:990)),'Rock detail level');
  await inspect(page,offline?'offline':'full');
  return page;
}

async function exercise(page) {
  const stock=()=>page.evaluate(()=>['kin','wood','flint','stone','food'].map(id=>+document.getElementById(id).textContent));
  const press=key=>page.keyboard.press(key);
  const place=()=>page.locator('#placement').innerText();
  const status=async expected=>{
    await page.waitForFunction(value=>document.getElementById('placement').innerText===value,expected,{timeout:7000})
      .catch(async()=>assert.equal(await place(),expected));
  };
  const initial=[8,42,28,36,55];
  assert.deepEqual(await stock(),initial);
  await press('2');
  await page.mouse.move(640,110);
  await status('Beyond the valley');
  await press('Enter');
  assert.deepEqual(await stock(),initial);
  // Projected centre of the open eastern building plot, in CSS pixels.
  await page.mouse.move(739,512);
  await status('Ready to build');
  await page.click('[data-key="]"]');
  await inspect(page,'plan');
  await press('Enter');
  assert.deepEqual(await stock(),[10,32,24,36,55]);
  await press('2');
  await status('Site occupied');
  await press('Escape');
  await press('5');
  await press('6');
  assert.deepEqual(await stock(),[10,28,24,36,67]);
  await press('t');
  await press('h');
  assert(!await page.locator('#hud').isVisible());
  await press('h');
  await press('b');
  assert(await page.locator('#guide').isVisible());
  await press('Escape');
  await press('Space');
  await page.waitForFunction(()=>document.getElementById('fuel').innerText!=='100');
  await press('Space');
  await inspect(page,'built');
  const [download]=await Promise.all([page.waitForEvent('download'),press('p')]);
  assert.equal(download.suggestedFilename(),'solstice-river.png');
  const png=fs.readFileSync(await download.path());
  assert.equal(png.toString('hex',0,8),'89504e470d0a1a0a');
  assert.equal(png.readUInt32BE(16),650);
  assert(png.length>50000);
  if (screenshots) await download.saveAs(path.join(temp,'browser-photo.png'));
  await download.delete();
}

(async()=>{
  const browser=await chromium.launch({
    headless:true,executablePath:process.env.SOLSTICE_CHROME,
    args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--disable-background-networking']
  });
  try {
    const offline=await start(browser,true);
    await exercise(offline);
    await offline.close();
    console.log('Passed file:// startup, compact meshes, construction, economy, guide, sky, pause and photo export');
    const full=await start(browser,false);
    await full.close();
    console.log('Passed all eight full GLB loads through locally intercepted HTTPS and the full WebGL frame');
    assert.deepEqual(failures,[]);
  } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});

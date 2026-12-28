// Optional regression test. Run with Node and an existing Playwright Chromium install.
"use strict";
const {chromium} = require("playwright");
const assert = require("node:assert/strict");
const {pathToFileURL, fileURLToPath} = require("node:url");
const path = require("node:path");
const fs = require("node:fs");
const site = pathToFileURL(path.resolve(__dirname,"../index.html")).href;
const stop = m => {throw new Error(m);};

async function run(){
  const browser = await chromium.launch({headless:true});
  const errors = [];
  try {
    const page = await browser.newPage({viewport:{width:1440,height:950},offline:true});
    page.on("pageerror",e=>errors.push(e.message));
    page.on("console",message=>{ if(message.type()==="error") errors.push(message.text()); });
    page.on("request",request=>{ if(/^https?:/i.test(request.url())) errors.push(request.url()); });
    await page.goto(site);
    await page.evaluate(async () => {
      const images = [...document.images];
      images.forEach(im=>im.loading="eager");
      await Promise.all(images.map(im=>im.decode()));
    });
    assert.equal(await page.locator("img").count(),7);
    const select = (id,value) => page.locator("#"+id+" [data-value='"+value+"']").click();
    const read = id => page.locator("#"+id).textContent();
    const testLink = url => {
      if (url.startsWith("file:") && !fs.existsSync(fileURLToPath(url))) stop("Missing "+url);
    };
    for(const url of await page.locator("a").evaluateAll(links=>links.map(a=>a.href))) testLink(url);
    const data = JSON.parse(await read("evidence"));
    await page.locator("#theme").click();
    assert.equal(await read("theme").then(text=>text.trim()),"Raw Limestone");
    await page.reload();
    assert.equal(await page.locator("html").getAttribute("data-theme"),"lime");
    await page.locator("#theme").click();
    for(const key of ["open","nonzero","positive"]){
      await select("conditions",key);
      const info = data.proof[key];
      assert.equal(await read("source"),info.source);
      assert.ok((await read("elf-size")).includes(info.size+" B"));
      assert.equal(await page.locator(".ins").count(),info.asm.length);
      await page.locator("#asm-toggle").click();
      for(const [,bytes] of info.asm) assert.ok((await read("assembly")).includes(bytes));
      await page.locator("#asm-toggle").click();
    }
    const verdicts={
      open:["Quotient = 12","Quotient = -4","Guard would trap","Guard would trap"],
      nonzero:["Quotient = 12","Quotient = -4","Guard would trap","Outside"],
      positive:["Quotient = 12","Outside","Outside","Outside"]
    };
    for(const [condition,expected] of Object.entries(verdicts)){
      await select("conditions",condition);
      for(const [index,id] of ["normal","negative","overflow","zero"].entries()){
        await select("operands",id);
        assert.ok((await read("trial-outcome")).startsWith(expected[index]));
      }
    }
    console.log("All 12 illustrative contract/input pairs passed.");
    await page.locator("#conditions button").nth(0).focus();
    await page.keyboard.press("Enter");
    assert.match(await read("verdict"),/Guarded/);
    let regions=0;
    for(const [target,set] of Object.entries(data.native)){
      await page.locator("[data-native='"+target+"']").click();
      assert.equal(await read("file-size"),Math.min(...Object.values(set).map(x=>x.offsets.at(-1))).toLocaleString("en-US")+" B");
      for(const [who,im] of Object.entries(set)){
        await select("emitter",who);
        assert.ok((await read("digest")).includes(im.sha256));
        const raw=Buffer.from(im.data,"base64");
        assert.equal(await read("file-size"),raw.length.toLocaleString("en-US")+" B");
        const cmd = await read("emit-cmd");
        assert.ok(cmd.includes(who === "stone" ? "--emit "+target : "emit-"+target));
        for(let i=0;i<im.offsets.length-1;i++){
          await select("regions",i);
          assert.equal(await page.locator("#map button").nth(i).getAttribute("aria-pressed"),"true");
          const first = await page.locator(".bytes-live").first().textContent();
          assert.equal(first.trim(),raw[im.offsets[i]].toString(16).padStart(2,"0").toUpperCase());
          regions++;
        }
        await page.locator("#map button").first().click();
        assert.ok(await page.locator("#prev").isDisabled());
        await page.locator("#next").click();
        assert.ok(await page.locator("#prev").isEnabled());
        await page.locator("#seek").focus();
        await page.keyboard.press("End");
        assert.ok(await page.locator("#next").isDisabled());
        const last = await page.locator(".bytes-live").last().textContent();
        assert.equal(last.trim(),raw.at(-1).toString(16).padStart(2,"0").toUpperCase());
      }
    }
    console.log("Two themes, three proof cases, six binaries and "+regions+" file regions passed.");
    await page.locator("#bench-data summary").click();
    for (const key of ["tls","kem","aes","zstd"]) {
      await select("stack-options",key);
      const expected = {tls:"X25519MLKEM768",kem:"1,184 B",aes:"2,695.44 MiB/s",zstd:"55 of 55"};
      assert.ok((await read("stack-content")).includes(expected[key]));
      assert.match(await page.locator(".notice").textContent(),/audit is pending/);
      for(const url of await page.locator("#stack-content a").evaluateAll(links=>links.map(a=>a.href))) testLink(url);
    }
    for(let i=0;i<4;i++){
      await select("workload",i);
      const group = data.bench[i];
      assert.equal(await read("bench-output"),group.output);
      testLink(await page.locator("#bench-source").evaluate(a=>a.href));
      for (const metric of ["peak_rss_mb","median_ms"]){
        await select("measure",metric);
        for(const all of [false,true]){
          await page.locator("#all-rows").setChecked(all);
          const numbers = await page.locator(".chart-value").allTextContents();
          const rows = all ? group.rows : [group.rows[0],group.rows[[1,3,1,2][i]]];
          assert.equal(numbers.length,rows.length);
          numbers.forEach((text,j)=>assert.equal(parseFloat(text.replaceAll(",","")),rows[j][metric]));
        }
      }
    }
    console.log("Four stack views and 16 chart configurations passed.");
    await page.locator("#terms summary").click();
    await page.locator("#proof summary").click();
    await select("conditions","nonzero");
    await page.locator("#asm-toggle").click();
    for(const width of [320,360,390,430,510,550,720,750,768,820,930,931,1024,1200,1440,1600]){
      await page.setViewportSize({width,height:900});
      await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
      const overflow=await page.evaluate(()=>{
        const problems=[];
        if(document.documentElement.scrollWidth>innerWidth+1) problems.push("page");
        for(const el of document.querySelectorAll(".site-head,button, .hero-copy, .rail, .code-body, .control-main, #hex, #stack-content, .workbench, .gallery, .notice")){
          if(el.clientWidth && el.scrollWidth>el.clientWidth+1) problems.push(el.id||el.className||el.textContent.slice(0,18));
        }
        document.querySelectorAll(".chart-row").forEach((row,i)=>{
          if(row.getBoundingClientRect().right>document.querySelectorAll(".chart-value")[i].getBoundingClientRect().left-3) problems.push("SVG labels");
        });
        return problems;
      });
      if(overflow.length) errors.push(width+"px overflow in "+overflow.join(", "));
    }
    console.log("Checked 16 viewport widths, 320–1600 px, with details open.");
    if(process.env.AXE_PATH) {
      await page.addScriptTag({path:process.env.AXE_PATH});
      for(const skin of ["slate","lime"]){
        const issues=await page.evaluate(async()=> (await axe.run(document,{runOnly:{type:"tag",values:["wcag2a","wcag2aa","wcag21a","wcag21aa"]}})).violations.map(v=>[v.id,v.nodes.slice(0,4).map(n=>[n.target,n.failureSummary])]));
        if(issues.length) errors.push(skin+" accessibility "+JSON.stringify(issues));
        await page.locator("#theme").click();
      }
    }
    assert.deepEqual(errors,[]);
    console.log("Offline Chromium passed with no script errors, remote requests or detected overflow.");
  } finally {
    await browser.close();
  }
}
run().catch(e=>{console.error(e);process.exitCode=1;});

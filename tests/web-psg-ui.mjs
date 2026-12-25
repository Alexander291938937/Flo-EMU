// Browser smoke: use the actual offline page and a synthetic single-tone K7.
// Run with Playwright available and chromium installed (no audible output).
import { chromium } from 'playwright';
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
const block=(kind,bytes)=>Buffer.from([...Array(10).fill(1),0x3c,0x5a,kind,bytes.length+2,...bytes,(-bytes.reduce((a,b)=>a+b,0))&255]);
const code=[0x8a,0x0f,0x90,0xbf,0xdf,0xff].flatMap(v=>[0x86,v,0xb7,0xa7,0xff]).concat([0x20,0xfe]);
const tape=Buffer.concat([block(0,[...Buffer.from("PSGTEST BIN"),2,0,0]),block(1,[0,0,code.length,0x32,0,...code,255,0,0,0x32,0]),block(255,[])]);
const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined,args:['--mute-audio','--no-sandbox','--autoplay-policy=no-user-gesture-required']});
try {
 const page=await browser.newPage({viewport:{width:1440,height:1000}});
 const errors=[];page.on('pageerror',e=>errors.push(String(e)));
 page.on('dialog',async d=>{if(d.type()==='confirm'&&d.message().startsWith('Caricare e avviare subito questo nastro?'))await d.accept();else {errors.push(d.message());await d.dismiss()}});
 await page.addInitScript(()=>{
  window.pcmStats={count:0,peak:0,edges:0,last:0};
  function sample(a){if(!(a instanceof Float32Array))return;let s=window.pcmStats;for(let x of a){s.peak=Math.max(s.peak,Math.abs(x));if((x>0)!==(s.last>0))s.edges++;s.last=x;s.count++}}
  const mp=MessagePort.prototype.postMessage;MessagePort.prototype.postMessage=function(a,...rest){sample(a);return mp.call(this,a,...rest)};
  const cb=AudioBuffer.prototype.copyToChannel;AudioBuffer.prototype.copyToChannel=function(a,...rest){sample(a);return cb.call(this,a,...rest)};
 });
 await page.goto(new URL('../index.html',import.meta.url).href);
 await page.waitForTimeout(1500);
 await page.locator('[data-tab="preferences"]').click();
 await page.locator('[data-option="sound"]').click();
 assert.equal(await page.locator('#psgAddress').inputValue(),'0');
 await page.locator('#psgAddress').selectOption('255');
 await page.locator('#enableAudio').click();
 await page.waitForTimeout(500);
 await page.locator('#tapeFile').setInputFiles({name:'psgtest.k7',mimeType:'application/octet-stream',buffer:tape});
 await page.waitForFunction(()=>document.getElementById("tapeInfo").textContent.includes("Gioco caricato"),{},{timeout:20000});
 console.log("Synthetic K7:",await page.locator("#tapeInfo").textContent());
 await page.waitForTimeout(1000);
 assert.equal(await page.locator('#psgAddress').inputValue(),'255');
 await page.evaluate(()=>window.pcmStats={count:0,peak:0,edges:0,last:0});
 await page.waitForTimeout(1500);
 const on=await page.evaluate(()=>window.pcmStats);console.log('PSG ON PCM:',on);
 await page.locator('[data-tab="preferences"]').click();
 await page.locator('[data-option="sound"]').click();
 await page.locator('#psgAddress').selectOption('0');
 await page.waitForTimeout(1500);
 await page.evaluate(()=>window.pcmStats={count:0,peak:0,edges:0,last:0});
 await page.waitForTimeout(1500);
 const off=await page.evaluate(()=>window.pcmStats);console.log('PSG OFF PCM:',off,'errors:',errors);
 assert.ok(on.count>10000&&on.peak>.03&&on.edges>100,'No PSG samples submitted to Web Audio');
 assert.ok(off.count>10000&&off.peak<.01,'PSG output did not mute');
 assert.deepEqual(errors,[]);
 console.log('PASS real HTML control + synthetic K7 + Web Audio submission (muted host)');
} finally {await browser.close()}

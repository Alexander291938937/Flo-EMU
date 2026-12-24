// Verifica il codice JavaScript effettivamente incluso nell'HTML autonomo.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { runInNewContext } from 'node:vm';
const html=readFileSync(new URL('../index.html', import.meta.url),'utf8');
const scripts=[...html.matchAll(/<script(?: type="module")?>([\s\S]*?)<\/script>/g)];
assert.equal(scripts.length,2);
for(const [,script] of scripts) assert.ok(html.includes('sha256-'+createHash('sha256').update(script).digest('base64')), 'CSP hash mismatch');
const start=html.indexOf('var e=Object.defineProperty');
const end=html.indexOf('var At=',start);
assert.ok(start>=0&&end>start,'Core JS non trovato');
const core=html.slice(start,end);
const test=`const check=(v,msg)=>{if(!v)throw Error(msg)};
let sample=Ot();check(!multiStageBIN(sample),"simple misclassified");check(Et(sample).chunks.length>0,"simple direct disabled");
let multi=new Uint8Array(sample.length+sample.length);multi.set(sample);multi.set(sample,sample.length);check(multiStageBIN(multi),"multistage not detected");
let real=new wt(0,{firmware:new Uint8Array(65536),monitorPullUp:true});real.tape.mount(multi);real.tape.playing=true;
for(let repeat=0;repeat<3;repeat++){real.bus.system.a.configure(0x3e);let parked=real.tape.position;for(let i=0;i<500;i++)real.bus.idle();check(real.tape.position===parked&&real.tape.playing,"motor off drift or disarm");real.bus.system.a.configure(0x36);for(let i=0;i<1000;i++)real.bus.idle();check(real.tape.position===parked+1000,"resume offset wrong")}
let parked=real.tape.position;real.bus.system.a.configure(0x3e);let state=real.serialize();real.tape.position+=1234;real.deserialize(state);check(real.tape.position===parked&&real.tape.playing,"restored tape transport");for(let i=0;i<500;i++)real.bus.idle();check(real.tape.position===parked,"state motor drift");
let demo=new wt(0);demo.tape.mount(sample);demo.tape.playing=true;for(let i=0;i<1000;i++)demo.bus.idle();check(demo.tape.position===1000,"demo transport regressed");
let running=true, simulated=0, executed=0;
check(fastTapeBatch(()=>running,()=>{executed++;simulated+=3;if(executed===2)running=false},()=>simulated)===2,"warp did not stop when motor stopped");
check(executed===2,"warp consumed extra frame");
executed=0;simulated=0;
check(fastTapeBatch(()=>true,()=>{executed++;simulated+=3},()=>simulated,12,128)===4,"warp missed time budget");
check(fastTapeBatch(()=>false,()=>{throw Error("parked motor advanced")},()=>0)===0,"warp parked motor");
check(fastTapeBatch(()=>true,()=>{},()=>0,12,128)===128,"warp max frames");
const levels=[0,97,124,144,159,172,184,194,204,212,221,228,235,242,249,255];
for(let i=0;i<16;i++)check(ef9369Output[i*17]===levels[i],"EF9369 level mismatch "+i);
const rgba=new Uint8ClampedArray(4096*4),out=new Uint8ClampedArray(rgba.length);
for(let v=0;v<4096;v++){rgba[v*4]=(v&15)*17;rgba[v*4+1]=(v>>4&15)*17;rgba[v*4+2]=(v>>8&15)*17;rgba[v*4+3]=255}
const original=rgba.slice();
check(presentEF9369(rgba,out)===out,"hardware path did not reuse output");
for(let v=0;v<4096;v++){check(out[v*4]===levels[v&15]&&out[v*4+1]===levels[v>>4&15]&&out[v*4+2]===levels[v>>8&15]&&out[v*4+3]===255,"RGB444 mismatch");check(paletteCSS(v)==="#"+[out[v*4],out[v*4+1],out[v*4+2]].map(n=>n.toString(16).padStart(2,"0")).join(""),"debug swatch mismatch")}
check(rgba.every((v,i)=>v===original[i]),"canonical framebuffer modified");
check(presentEF9369(rgba,out,false)===rgba,"linear compatibility");
check(paletteCSS(0x10f,false)==="#ff0011","BGR channel order");
const inplace=rgba.slice();presentEF9369(inplace,inplace);check(inplace.every((v,i)=>v===out[i]),"in-place composite");
const openFixture=new Uint8Array(65536).fill(255),magic=[80,67,49,50,56,79,80,78];
for(let bank=0;bank<4;bank++){let base=bank*16384;openFixture.set(magic,base);openFixture[base+8]=bank}
for(let base of [0,16384]){openFixture[base+16382]=0xf0;openFixture[base+16383]=0x00}
check(openPc128Firmware(openFixture),"OPEN structure missed");
const bad=openFixture.slice();bad[0x8008]=3;check(!openPc128Firmware(bad),"wrong bank accepted");
const wrong=openFixture.slice();wrong[0x4000]=0;check(!openPc128Firmware(wrong),"wrong magic accepted");
const reset=openFixture.slice();reset[0x7ffe]=0;check(!openPc128Firmware(reset),"invalid monitor accepted");
check(!openPc128Firmware(openFixture.slice(0,32768)),"wrong size accepted");
console.log("PASS simple direct, multi-stage, 3 pause/resume, state, demo, warp budget, all 4096 EF9369 RGB colors, linear compatibility and structural OPEN ROM checks");
`;
runInNewContext('const model="pc128",isNR=false;\n'+core+test,{console});

import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
const html=readFileSync(new URL('../index.html',import.meta.url),'utf8');
const core=html.slice(html.indexOf('class Sn76489 {'),html.indexOf('var At='));
const test=`
const check=(v,m)=>{if(!v)throw Error(m)};
const m=new wt(0,{firmware:new Uint8Array(65536),monitorPullUp:true}), b=m.bus, p=m.psg;
const tone=(a,ch,d,v=0)=>{b.write(a,0x80|(ch<<5)|(d&15));b.write(a,(d>>4)&63);b.write(a,0x90|(ch<<5)|v)};
tone(0xa7ff,0,250);check(!p.started&&p.level()===0,"off");
p.select(255);tone(0xa7fe,0,250);check(!p.started,"wrong address");
tone(0xa7ff,0,250);check(p.tone[0]===250&&p.attenuation[0]===0&&b.peek(0xa7ff)===255,"latch/read");
m.sound.reset();let edges=0,prev=p.polarity[0],peak=0,total=0;
for(let i=0;i<1000000;i++){b.idle();if(prev!==p.polarity[0]){edges++;prev=p.polarity[0]}if(m.sound.count===4096){for(let j=0;j<m.sound.count;j++)peak=Math.max(peak,Math.abs(m.sound.samples[j]));total+=m.sound.count;m.sound.count=0}}
total+=m.sound.count;check(edges>=893&&edges<=895&&total===48000&&peak>.02,"frequency/PCM");
b.write(0xa7ff,0x9f);check(p.level()===0,"mute");
tone(0xa7ff,1,100,6);tone(0xa7ff,2,320,8);check(p.tone[1]===100&&p.tone[2]===320,"channel registers");
b.write(0xa7ff,0xe7);b.write(0xa7ff,0xf0);check(p.noisePeriod()===640,"tone noise");tone(0xa7ff,2,100,15);check(p.noisePeriod()===200,"noise rate update");
let old=p.lfsr;for(let i=0;i<30000;i++)b.idle();check(p.lfsr!==old&&p.lfsr!==0,"white noise frozen");
b.write(0xa7ff,0xe0);check(p.noisePeriod()===32&&p.lfsr===0x10000,"periodic noise");
b.write(0xa7ff,0xe1);check(p.noisePeriod()===64,"fixed noise 1");b.write(0xa7ff,0xe2);check(p.noisePeriod()===128,"fixed noise 2");
p.select(254);tone(0xa7ff,0,250);check(!p.started,"wrong FF jumper");
tone(0xa7fe,0,250,3);tone(0xa7fe,2,120,7);b.write(0xa7fe,0xe7);b.write(0xa7fe,0xf4);
for(let i=0;i<12345;i++)b.idle();
const raw=new Uint8Array(32);p.save(raw);console.log("STATE "+Array.from(raw,x=>x.toString(16).padStart(2,"0")).join(""));
const state=m.serialize(),restored=new wt(0,{firmware:new Uint8Array(65536),monitorPullUp:true}),a=new Uint8Array(32);
restored.deserialize(state);restored.psg.save(a);check(a.every((x,i)=>x===raw[i]),"state");
for(let i=0;i<20000;i++){b.idle();restored.bus.idle();check(p.level()===restored.psg.level(),"restored drift")}
const invalid=state.slice();invalid[928]=17;let rejected=false;try{restored.deserialize(invalid)}catch{rejected=true}check(rejected&&restored.psg.address===254,"invalid state accepted");
m.reset();check(p.address===254&&!p.started&&p.level()===0,"reset");
p.select(0);p.save(a);check(a.every(x=>x===0),"legacy padding");
console.log("PASS web SN76489AN: jumpers, tone/noise, 447 Hz ("+edges+" transitions), "+total+" PCM samples, state/reset");
`;
runInNewContext('const model="pc128",isNR=false;\n'+core+'{'+test+'}',{console});

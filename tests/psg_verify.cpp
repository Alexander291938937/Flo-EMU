#include "machine.hpp"
#include "state.hpp"
#include "desktop_tools.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <memory>
#include <iomanip>
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static void tone(flo::Bus& b,int addr,int ch,int div,int attenuation=0){
    b.write(addr,0x80|(ch<<5)|(div&15));
    b.write(addr,(div>>4)&63);
    b.write(addr,0x90|(ch<<5)|attenuation);
}
int main() try{
    auto machine=std::make_unique<flo::Machine>();
    auto& b=machine->bus;
    b.audio.enabled=true;
    tone(b,0xa7ff,0,250);
    for(int i=0;i<2000;++i)b.idle();
    check(!b.psg.started && b.psg.level()==0,"default off");
    b.psg.select(255);
    tone(b,0xa7fe,0,250);
    check(!b.psg.started,"wrong address accepted");
    tone(b,0xa7ff,0,250);
    check(b.psg.tone[0]==250&&b.psg.attenuation[0]==0&&b.peek(0xa7ff)==255,"latch or read");
    b.audio.pcm.clear();b.audio.samplePhase=0;b.audio.dc=0;
    int edges=0,prev=b.psg.polarity[0];
    for(int i=0;i<1000000;++i){b.idle();if(prev!=b.psg.polarity[0]){++edges;prev=b.psg.polarity[0];}}
    check(edges>=893&&edges<=895,"wrong tone frequency");
    check(b.audio.pcm.size()==48000,"wrong PCM sample count");
    auto peaks=std::minmax_element(b.audio.pcm.begin()+1000,b.audio.pcm.end());
    check(*peaks.first < -500 && *peaks.second > 500,"PSG not mixed to PCM");
    b.write(0xa7ff,0x9f);check(b.psg.level()==0,"mute");
    tone(b,0xa7ff,1,100,6);tone(b,0xa7ff,2,320,8);
    check(b.psg.tone[1]==100&&b.psg.tone[2]==320&&b.psg.attenuation[1]==6&&b.psg.attenuation[2]==8,"channel registers");
    b.write(0xa7ff,0xe7);b.write(0xa7ff,0xf0);
    check(b.psg.noisePeriod()==640,"tone-2 noise rate");
    tone(b,0xa7ff,2,100,15);
    check(b.psg.noisePeriod()==200,"tone-2 noise rate update");
    const auto old=b.psg.lfsr;for(int i=0;i<30000;++i)b.idle();
    check(old!=b.psg.lfsr&&b.psg.lfsr!=0,"white noise frozen");
    b.write(0xa7ff,0xe0);check(b.psg.noisePeriod()==32&&b.psg.lfsr==0x10000,"periodic noise reset");
    b.write(0xa7ff,0xe1);check(b.psg.noisePeriod()==64,"fixed noise rate 1");
    b.write(0xa7ff,0xe2);check(b.psg.noisePeriod()==128,"fixed noise rate 2");
    b.psg.select(254);tone(b,0xa7ff,0,250);check(!b.psg.started,"wrong jumper FF");
    // Same deterministic trace as web.
    tone(b,0xa7fe,0,250,3);tone(b,0xa7fe,2,120,7);b.write(0xa7fe,0xe7);b.write(0xa7fe,0xf4);
    // Start from same clock state in both cores via explicit fresh chip.
    for(int i=0;i<12345;++i)b.idle();
    std::array<std::uint8_t,flo::Sn76489::stateBytes> raw{},actual{};
    b.psg.save(raw.data());
    std::cout << "STATE ";
    for(auto byte:raw)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<int(byte);
    std::cout<<std::dec<<"\n";
    auto state=flo::encodeState(*machine);auto restored=std::make_unique<flo::Machine>();
    flo::decodeState(*restored,state);
    restored->bus.psg.save(actual.data());check(raw==actual,"state restore");
    for(int i=0;i<20000;++i){b.idle();restored->bus.idle();check(b.psg.level()==restored->bus.psg.level(),"restored oscillator drift");}
    flo::RewindHistory history;
    b.frames=5;history.capture(*machine);b.psg.save(raw.data());b.frames=10;
    b.psg.select(0);check(history.back(*machine,5),"rewind failed");b.psg.save(actual.data());check(raw==actual,"rewind lost chip");
    machine->reset();check(b.psg.address==254&&!b.psg.started&&b.psg.level()==0,"reset jumper or silence");
    // Legacy state extension all zeros.
    b.psg.select(0);b.psg.save(actual.data());check(std::all_of(actual.begin(),actual.end(),[](auto n){return n==0;}),"legacy zero padding");
    auto bad=raw;bad[28]=17;try{b.psg.load(bad.data());throw std::logic_error("invalid accepted");}catch(const std::runtime_error&){}
    check(b.psg.address==0,"invalid state mutated chip");
    std::cout<<"PASS SN76489AN: off, FE/FF, 3 tones, 447 Hz ("<<edges<<" transitions), PCM, attenuation, noise, reset/save/rewind\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}

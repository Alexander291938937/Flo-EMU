#include "machine.hpp"
#include "demo_tools.hpp"
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void word(flo::Bytes& data,std::uint32_t n,unsigned count) {
    for (unsigned i=0;i<count;++i) data.push_back(static_cast<std::uint8_t>(n>>(8*i)));
}
void pcm(flo::Bytes& data,const flo::Bytes& signal,unsigned rate,unsigned width,unsigned channels,bool fast) {
    // Fixture WAV generator independent of the production WAV exporter.
    flo::Bytes samples;
    const std::uint64_t divisor=fast?4000000:2000000;
    for (std::uint64_t i=0;i<signal.size();++i) {
        const auto count=(i+1)*833*rate/divisor-i*833*rate/divisor;
        const auto first=width==1 ? (signal[i]?225:25)
                                  : static_cast<std::uint16_t>(signal[i]?24000:-24000);
        for (std::uint64_t n=0;n<count;++n) {
            word(samples,first,width);
            if (channels==2) word(samples,width==1?128:0,width);
        }
    }
    data={'R','I','F','F'};
    word(data,static_cast<std::uint32_t>(36+samples.size()+(samples.size()&1)),4);
    data.insert(data.end(),{'W','A','V','E','f','m','t',' '});
    word(data,16,4); word(data,1,2); word(data,channels,2);
    word(data,rate,4); word(data,rate*channels*width,4);
    word(data,channels*width,2); word(data,width*8,2);
    data.insert(data.end(),{'d','a','t','a'});
    word(data,static_cast<std::uint32_t>(samples.size()),4);
    data.insert(data.end(),samples.begin(),samples.end());
    if (samples.size()&1) data.push_back(0);
}
std::uint32_t crc32(const flo::Bytes& bytes) {
    std::uint32_t crc=0xffffffff;
    for (auto v:bytes) {
        crc^=v;
        for (int bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
void playbackOnOutput(flo::Machine& m,const flo::Bytes& pulses,bool fast) {
    // Program PIA PA6 as output and feed the same FM waveform that the
    // cassette reader expects. Bus::write/idle exercise live recording.
    m.bus.write(0xa7c2,0);
    m.bus.write(0xa7c0,0x40);
    m.bus.write(0xa7c2,4);
    m.startTapeRecording();
    std::uint64_t elapsed=0;
    for (unsigned sample:pulses) {
        const auto count=fast?(elapsed++%4==0?209:208):(elapsed++%2==0?417:416);
        m.bus.write(0xa7c0,sample?0x40:0);
        for (int i=1;i<count;++i) m.bus.idle();
    }
}
void verify(const flo::Bytes& expected,bool fast,std::size_t size,std::uint32_t crc) {
    flo::Machine m;
    if (fast) m.bus.firmware.assign(65536,0); // Carrier flag only; no firmware needed.
    m.loadTape(expected,false);
    const auto signal=m.bus.wave;
    require(signal.size()==size && crc32(signal)==crc,"FM waveform differs from v0.3.1");
    playbackOnOutput(m,signal,fast);
    require(m.bus.tapeRecorder.has_value() && !m.bus.playing,"Recorder did not start");
    m.stopTape();
    require(!m.bus.tapeRecorder && !m.bus.playing,"Recorder did not stop");
    require(m.exportTape()==expected,"Recorded K7 differs from input");

    const auto exportedWav=m.exportTapeWav();
    require(flo::cassetteFromWav(exportedWav)==expected,"Exported WAV did not decode to K7");
    flo::Bytes fixture;
    for (const auto& parameters:std::array<std::array<unsigned,3>,3>{
             {{48000,1,1},{44100,2,2},{96000,2,1}}}) {
        pcm(fixture,signal,parameters[0],parameters[1],parameters[2],fast);
        m.loadTape(fixture,false);
        require(m.exportTape()==expected,"WAV PCM import did not produce expected K7");
    }
    fixture.resize(50);
    try { m.loadTape(fixture,false); }
    catch (const std::runtime_error&) {
        require(m.exportTape()==expected,"Invalid WAV changed tape");
        return;
    }
    throw std::runtime_error("Truncated WAV was accepted");
}
}
int main() try {
    // Guest motor gate: PLAY remains armed, but no bytes are consumed while
    // the 6821 CA2 control signal is high or not set to manual output.
    flo::Machine deck;
    deck.bus.firmware.assign(65536,0);
    auto sample=flo::sampleTape();
    require(!deck.loadTape(sample,false),"Mounted tape reported direct boot");
    require(deck.tapeBootCommand()==L"LOADM\"CASS:\",,R\n","BIN boot command");
    deck.bus.playing=true;
    deck.bus.write(0xa7c2,0x3e);
    for(int i=0;i<1000;++i) deck.bus.idle();
    require(deck.bus.position==0 && deck.bus.playing,"Motor off consumed tape");
    deck.bus.write(0xa7c2,0x36);
    for(int i=0;i<1000;++i) deck.bus.idle();
    require(deck.bus.position>0,"Motor on did not move tape");
    deck.bus.write(0xa7c2,0x3e);
    auto stopped=deck.bus.position;
    for(int i=0;i<1000;++i) deck.bus.idle();
    require(deck.bus.position==stopped && deck.bus.playing,"Pause lost tape position");
    deck.bus.write(0xa7c2,0x36);
    for(int i=0;i<1000;++i) deck.bus.idle();
    require(deck.bus.position>stopped,"Motor resume failed");
    auto multi=sample;
    multi.insert(multi.end(),{1,1,1,0x3c,0x5a,1,4,0x42,1,0xbd});
    require(!deck.loadTape(multi,true,true),"Multistage BIN did not fall back to sequential boot");
    require(deck.bus.tapeData==multi && !deck.bus.directTape && deck.bus.position==0,"Multistage payload lost");
    bool rejected=false;
    try { deck.loadTape(multi,true); } catch(const std::runtime_error&) { rejected=true; }
    require(rejected,"Legacy direct API accepted multistage tape");
    auto basicTape=sample;
    basicTape[10+4+11]=0; // Header kind BASIC instead of BIN: adjust checksum.
    basicTape[10+4+14]+=2;
    deck.loadTape(basicTape,false);
    require(deck.tapeBootCommand()==L"RUN\"CASS:\"\n","BASIC boot command");
    const flo::Bytes standard={1,1,1,1,1,1,1,1,1,1,0x3c,0x5a,1,4,1,2,253};
    const flo::Bytes extended={1,1,1,1,1,1,1,1,1,1,0x3c,0x5a,0,15,1,2,3,4,5,6,7,8,9,10,11,12,13,14,151};
    // Waveform CRC32s retained from the v0.3.1 cassette reference.
    verify(standard,false,872,0x73176b92);
    verify(standard,true,968,0xf5af5cbc);
    verify(extended,false,2864,0x2ac3277d);
    verify(extended,true,6560,0xd247cd79);
    std::cout << "K7 recording, legacy waveform checksums and WAV PCM import/export verified\n";
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }

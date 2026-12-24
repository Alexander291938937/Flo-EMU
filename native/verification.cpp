#include "machine.hpp"
#include "debug6809.hpp"
#include "desktop_tools.hpp"
#include "display.hpp"
#include "demo_tools.hpp"
#include "labs_core.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
namespace flo {
namespace {
void audioTest() {
    // Reference PCM collected from Python's Sound/Bus pair, 100 ticks per row.
    constexpr int levels[][4]={{0,1,63,0},{4,1,63,1},{0,0,0,0},{0,0,63,1}};
    const std::vector<std::int16_t> expected{
        21941,21853,21766,21679,6407,6381,6356,6330,6305,-476,
        -474,-472,-470,-468,17656,17585,17515,17445,17375
    };
    Bus bus;
    for (int i=0;i<100;++i) bus.idle();
    if (!bus.audio.pcm.empty() || bus.audio.samplePhase!=0) throw std::runtime_error("Audio disattivato");
    bus.audio.enabled=true;
    bus.ports[0].ddr=bus.ports[1].ddr=bus.ports[3].ddr=255;
    for (const auto& channel:levels) {
        bus.ports[0].latch=channel[0];
        bus.ports[1].latch=channel[1];
        bus.ports[3].latch=channel[2];
        bus.wave={static_cast<std::uint8_t>(channel[3])};
        bus.playing=true; bus.position=0; bus.signal=channel[3];
        for (int i=0;i<100;++i) bus.idle();
    }
    if (bus.audio.pcm!=expected) throw std::runtime_error("Audio PCM differisce dalla versione Python");
    AudioMixer mixer;
    for (int i=0;i<AudioMixer::clockRate*2;++i) mixer.tick(63,1,1);
    if (mixer.pcm.size()!=AudioMixer::sampleRate || mixer.samplePhase!=0)
        throw std::runtime_error("Campionamento audio 48 kHz o limite PCM");
}
}
int selfTest() {
    audioTest();
    Machine m;
    auto require=[](bool pass,const char* text) { if (!pass) throw std::runtime_error(text); };
    {
        Bytes open(65536,0xff);
        constexpr char magic[]="PC128OPN";
        for(unsigned bank=0;bank<4;++bank) {
            const unsigned base=bank*16384;
            std::copy(magic,magic+8,open.begin()+base);
            open[base+8]=bank;
            if(bank<2) {open[base+0x3000]=0x12;open[base+16382]=0xf0;open[base+16383]=0;}
        }
        require(hasPc128ResetVectors(open) && isOpenPc128Rom(open),"Riconoscimento ROM Open");
        open[3*16384+8]=1;
        require(hasPc128ResetVectors(open) && !isOpenPc128Rom(open),"ID banco ROM Open");
        open[3*16384+8]=3; open[32766]=0xc0;
        require(!hasPc128ResetVectors(open) && !isOpenPc128Rom(open),"Vettore reset ROM non valido");
        open.resize(65535);
        require(!hasPc128ResetVectors(open),"Dimensione ROM non valida");
    }
    m.loadProgram({0x10,0xCE,0x50,0x00,0x86,21,0x8B,21,0xB7,0x21,0x00,0x13},0x3000);
    for (int i=0;i<5;++i) m.cpu.step();
    require(m.cpu.a==42 && m.bus.peek(0x2100)==42 && m.cpu.wait==Cpu::Wait::sync,"6809");
    m.bus.cartridge.emplace(Bytes(524288,0),CartKind::flash);
    for (int i=0;i<32;++i) {
        m.bus.cartridge->data[i*16384+0x3000]=i;
        m.bus.write(0xFFE0+i,0);
        require(m.bus.peek(0xB000)==i,"BigRom");
    }
    m.loadTape({1,1,0x3c,0x5a,1,4,1,2,253},false);
    require(!m.bus.wave.empty() && !m.bus.playing,"K7");
    m.bus.playing=true;
    m.runFrame();
    require(m.bus.position>0,"K7 timing");
    m.reset();
    std::vector<std::uint32_t> pixels(640*200);
    m.render(pixels.data());
    require(std::any_of(pixels.begin(),pixels.end(),[&](auto v){return v!=pixels[0];}),"Demo image");
    m.runFrame();
    require(m.bus.frames==2,"Video clock");
    require(testDebuggerCore(),"Debugger 6809E");
    require(testDesktopTools(),"Strumenti desktop");
    require(testDisplay(),"Filtro CRT, PNG e palette 4096 colori");
    {
        // The display profile changes only host pixels, not emulated memory.
        Machine colors;
        colors.bus.mode=123; colors.bus.sys2=0;
        colors.bus.ram[0]=0x11; colors.bus.ram[8192]=0x11;
        colors.bus.write(0xA7DB,2); colors.bus.write(0xA7DA,0x81);
        colors.bus.write(0xA7DA,0xf5);
        colors.render(pixels.data(),PaletteProfile::linear);
        require(pixels[0]==0x118855 && pixels[15]==0x118855,"Palette lineare raster");
        colors.render(pixels.data(),PaletteProfile::ef9369);
        require(pixels[0]==0x61ccac && pixels[15]==0x61ccac,"Palette EF9369 raster");
        colors.render(pixels.data());
        require(pixels[0]==0x118855,"Default core compatibile");
    }
    require(lab::verifyLabs(),"Laboratori");
    m.reset(diagnosticRom());
    for(int i=0;i<8;++i) m.runFrame();
    m.render(pixels.data());
    require(std::any_of(pixels.begin(),pixels.end(),[&](auto v){return v!=pixels[0];}),"ROM diagnostica");
    require(blankDisk().size()==327680,"Floppy vuoto");
    m.reset();
    m.loadTape(sampleTape(),true);
    require(m.cpu.pc==0x2000,"Avvio K7");
    return 0;
}
void benchmark() {
    using Clock=std::chrono::steady_clock;
    const auto ms=[](auto t){return std::chrono::duration<double,std::milli>(t).count();};
    Machine m;
    std::vector<std::uint32_t> pixels(640*200);
    Clock::duration cpu{},video{};
    std::uint64_t checksum=0;
    for (int i=0;i<300;++i) {
        const auto start=Clock::now();
        m.runFrame();
        const auto mid=Clock::now();
        m.render(pixels.data());
        const auto end=Clock::now();
        cpu+=mid-start; video+=end-mid;
        checksum+=pixels[i*397];
    }
    std::cout << "CPU " << ms(cpu)/300 << " ms/frame; RGB " << ms(video)/300
              << " ms/frame (" << checksum << ")\n";
}
}

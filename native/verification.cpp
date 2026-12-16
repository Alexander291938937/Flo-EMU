#include "machine.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
namespace flo {
int selfTest() {
    Machine m;
    auto require=[](bool pass,const char* text) { if (!pass) throw std::runtime_error(text); };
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

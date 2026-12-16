#include "machine.hpp"
#include <iostream>

int main() {
    std::array<std::uint32_t,256> table{};
    for (unsigned i=0;i<table.size();++i) {
        auto n=i;
        for (int k=0;k<8;++k) n=(n>>1) ^ ((n&1)?0xedb88320u:0);
        table[i]=n;
    }
    flo::Bus bus;
    flo::Cpu cpu(bus);
    int page,op,p0,p1,p2,seed;
    while (std::cin>>page>>op>>p0>>p1>>p2>>seed) {
        bus=flo::Bus{};
        cpu.powerOn();
        cpu.pc=0x3000;
        cpu.dp=0x21;
        cpu.x=0x3400; cpu.y=0x3500; cpu.u=0x4600; cpu.s=0x4500;
        cpu.a=(seed*23+17)&255; cpu.b=(seed*39+13)&255; cpu.cc=(seed*37)&255;
        cpu.armed=true;
        const int address=0x3000;
        int n=0;
        if(page) bus.write(address+n++,page);
        for (int b:{op,p0,p1,p2}) bus.write(address+n++,b);
        for (int i=0;i<512;++i) {
            bus.write(0x2100+i,(i*7+seed)&255);
            bus.write(0x4400+i,(i*17+seed)&255);
        }
        const auto before=bus.cycles;
        bool failed=false;
        try { cpu.step(); } catch (...) { failed=true; }
        std::uint32_t ram=0xffffffffu;
        for (int v:bus.ram) ram=table[(ram^v)&255]^(ram>>8);
        std::cout << failed << ' ' << cpu.a << ' ' << cpu.b << ' ' << cpu.x << ' '
                  << cpu.y << ' ' << cpu.u << ' ' << cpu.s << ' ' << cpu.dp << ' '
                  << cpu.pc << ' ' << cpu.cc << ' ' << static_cast<int>(cpu.wait) << ' '
                  << cpu.armed << ' ' << bus.cycles-before << ' ' << (ram^0xffffffffu) << '\n';
    }
}

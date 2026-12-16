#include "demo_tools.hpp"
#include <algorithm>
#include <stdexcept>
namespace flo {
Bytes diagnosticRom() {
    Bytes code{0x10,0xce,0x5f,0xff};
    const auto store=[&](int value,int port) {
        code.insert(code.end(),{134,static_cast<std::uint8_t>(value),183,167,static_cast<std::uint8_t>(port)});
    };
    store(4,206);store(0,219);
    for (int i=0;i<16;++i) { store(i*16+15-i,218);store(i*3&15,218); }
    store(123,220);store(1,192);store(4,194);store(1,192);
    code.insert(code.end(),{0x8e,0,0,0x4f,0xa7,0x80,0x4c,0x8c,0x1f,0x40,0x26,0xf8,
                           0xb6,0xa7,0xcc,0x84,0x0f,0xb7,0xa7,0xdd,0x20,0xf6});
    Bytes rom(65536,255);
    for (unsigned bank=0;bank<4;++bank) {
        std::copy(code.begin(),code.end(),rom.begin()+bank*16384+12288);
        rom[bank*16384+16382]=0xf0; rom[bank*16384+16383]=0;
    }
    return rom;
}
Bytes sampleTape() {
    const auto rom=diagnosticRom();
    const Bytes exit{0x20,0xf6};
    const auto begin=rom.begin()+12288;
    const auto end=std::search(begin,rom.end(),exit.begin(),exit.end())+2;
    const auto length=static_cast<unsigned>(end-begin);
    Bytes data{0,static_cast<std::uint8_t>(length>>8),static_cast<std::uint8_t>(length),0x20,0};
    data.insert(data.end(),begin,end);
    data.insert(data.end(),{255,0,0,0x20,0});
    Bytes k7;
    const auto block=[&](int kind,const Bytes& payload) {
        k7.insert(k7.end(),10,1);
        k7.insert(k7.end(),{0x3c,0x5a,static_cast<std::uint8_t>(kind),
                           static_cast<std::uint8_t>(payload.size()+2)});
        unsigned sum=0;
        for (auto v:payload) {k7.push_back(v);sum+=v;}
        k7.push_back(static_cast<std::uint8_t>(0-sum));
    };
    block(0,{'S','P','E','T','T','R','O',' ','B','I','N',2,0,0});
    block(1,data);block(255,{});
    return k7;
}
Bytes blankDisk() {
    Bytes result(327680,229);
    std::fill(result.begin()+81920,result.begin()+86016,255);
    result[82176]=0; result[82217]=result[82218]=254;
    std::fill(result.begin()+82337,result.begin()+82432,254);
    return result;
}
void selectDemoMode(Machine& m,int mode) {
    if (mode!=0&&mode!=33&&mode!=36&&mode!=37&&mode!=38&&mode!=42&&mode!=123)
        throw std::invalid_argument("Modo demo non valido");
    m.reset();
    m.bus.demoMode=m.bus.mode=mode;
    if (mode!=123) for (int page:{2,3}) for (int y=0;y<200;++y) for (int x=0;x<40;++x) {
        const int offset=page*16384+40*y+x;
        m.bus.ram[offset]=static_cast<std::uint8_t>(x*7+y+page*8);
        m.bus.ram[offset+8192]=static_cast<std::uint8_t>(((x/3)<<4)|(y/14));
    }
}
}

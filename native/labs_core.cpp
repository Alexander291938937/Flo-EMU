#include "labs_core.hpp"
#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <sstream>
#include <stdexcept>

namespace flo::lab {
#include "labs_profiles.inc"
const wchar_t* const busNames[]={L"Palette",L"RAM",L"Standard",L"BigRom",L"Tastiera"};
const wchar_t* const cpuNames[]={L"Palette",L"Somma",L"Stack"};

const wchar_t* contact(Model model,int row,int col) {
    if (row<0 || row>=9 || col<0 || col>=8) return nullptr;
    return (model==Model::pc128?pc128:model==Model::mo6?mo6:mo5nr)[row][col];
}
static wchar_t upper(wchar_t c) {
    // The guest keyboard includes these Latin-1 labels independently of host locale.
    if (c>=L'\u00e0'&&c<=L'\u00fe'&&c!=L'\u00f7') return c-32;
    return std::towupper(c);
}
std::vector<Keystroke> mapText(Model model,std::wstring text) {
    std::vector<Keystroke> result;
    result.reserve(text.size());
    for (std::size_t i=0;i<text.size();++i) {
        const wchar_t ch=text[i];
        if (ch==L'\r' && i+1<text.size() && text[i+1]==L'\n') continue;
        const std::wstring wanted=ch==L' '?L"SPAZIO":ch==L'\n'||ch==L'\r'?L"INVIO":std::wstring(1,upper(ch));
        bool found=false;
        for (int r=0;r<9&&!found;++r) for (int c=0;c<8&&!found;++c) {
            const auto* label=contact(model,r,c);
            if (!label) continue;
            std::wistringstream tokens(label);
            std::wstring token;
            for (int n=0;tokens>>token;++n) {
                for (auto& v:token) v=upper(v);
                if (token==wanted) { result.push_back({r,c,n==1}); found=true; break; }
            }
        }
        // Like desktop Python, fail before injecting any of a partly unmappable paste.
        if (!found) throw std::invalid_argument("Carattere non disponibile sulla tastiera emulata.");
    }
    return result;
}
int physicalRam(int address,int page,int plane) {
    if (address<0 || address>=0xA000 || page<0||page>7||plane<0||plane>1)
        throw std::invalid_argument("Indirizzo RAM, pagina o piano non valido.");
    if (address<0x2000) return address+(plane?0:8192);
    if (address<0x6000) return 0x4000+(address&0x3FFF);
    return page*16384+(address&0x3FFF);
}
static std::wstring hex(int v,int width) {
    wchar_t result[16]{};
    std::swprintf(result,16,L"%0*X",width,static_cast<unsigned>(v));
    return result;
}
void BusLab::prepare(int lesson) {
    if (lesson<0||lesson>=5) throw std::invalid_argument("Prova del bus non valida.");
    static constexpr const wchar_t* guides[]={
        L"Leggi due volte e osserva l'indice della palette.",
        L"Scrivi 05 e osserva la pagina a $6000.",
        L"Leggi $BFFE, poi ispeziona il banco.",
        L"Scrivi a $FFF1 per il banco 17 o $FFFF per il 31.",
        L"Leggi PB7, poi scrivi $54 e rileggi."
    };
    guide=guides[lesson]; bus=Bus{}; history.clear();
    address=0xA7DA; value=0x3A;
    switch (lesson) {
    case 0:
        bus.write(0xA7DB,10); bus.write(0xA7DA,0x3A); bus.write(0xA7DA,7); bus.write(0xA7DB,10); break;
    case 1:
        bus.write(0xA7E7,16);
        for (int i=0;i<8;++i) { bus.write(0xA7E5,i); bus.write(0x6000,128+i); }
        bus.write(0xA7E5,2); address=0xA7E5; value=5; break;
    case 2: case 3: {
        const int banks=lesson==3?32:4;
        Bytes data(banks*16384);
        for (int i=0;i<banks;++i) std::fill_n(data.begin()+i*16384,16384,i);
        bus.cartridge.emplace(std::move(data),lesson==3?CartKind::flash:CartKind::standard);
        address=lesson==3?0xFFF1:0xBFFE; value=0; break;
    }
    case 4:
        bus.write(0xA7C0,8); bus.write(0xA7C1,127); bus.write(0xA7C2,4);
        bus.write(0xA7C3,4); bus.write(0xA7C0,8); bus.write(0xA7C1,86);
        bus.keys[3]=32; address=0xA7C1; value=84; break;
    }
    action(0,address);
}
int BusLab::action(int kind,int addr,int data) {
    if (kind<0||kind>2||addr<0||addr>65535||data<0||data>255)
        throw std::invalid_argument("Indirizzo o byte non valido.");
    static constexpr const wchar_t* labels[]={L"Ispeziona    ",L"Leggi        ",L"Scrivi       "};
    if (kind==2) bus.write(addr,data);
    else data=kind==1?bus.read(addr):bus.peek(addr);
    auto cycles=std::to_wstring(bus.cycles);
    if (cycles.size()<6) cycles.insert(cycles.begin(),6-cycles.size(),L' ');
    history.insert(history.begin(),cycles+L"    "+labels[kind]+L"$"+hex(addr,4)+L"       $"+hex(data,2));
    if (history.size()>8) history.pop_back();
    return data;
}
void CpuLab::load(int selected) {
    const std::vector<Instruction>* programs[]={&programPalette,&programSomma,&programStack};
    if (selected<0||selected>=3) throw std::invalid_argument("Programma CPU non valido.");
    lesson=selected;
    lines=*programs[lesson];
    bus=Bus{};
    cpu.powerOn();
    cpu.pc=0x2000;
    bus.cycles=0;
    for (const auto& instruction:lines) {
        int address=instruction.address;
        for (auto byte:instruction.bytes) bus.ram[bus.ramOffset(address++)]=byte;
    }
}
void CpuLab::run(int count) {
    for (int i=0;i<count && cpu.wait==Cpu::Wait::running;++i) {
        if (std::none_of(lines.begin(),lines.end(),[&](const auto& n){ return n.address==cpu.pc; })) break;
        cpu.step();
    }
}
bool verifyLabs() {
    if (physicalRam(0x6000,2,0)!=0xA000 || physicalRam(0,0,1)!=0 || physicalRam(0,0,0)!=0x2000)
        return false;
    const auto text=mapText(Model::pc128,L"A\r\n!");
    if (text.size()!=3 || text[0].row!=3 || text[0].column!=5 || text[0].shift ||
        text[1].row!=4 || text[1].column!=6 || !text[2].shift || contact(Model::mo5nr,8,0))
        return false;
    BusLab b;
    b.prepare(0);
    if (b.action(0,b.address)!=0x3A || b.bus.index!=10 || b.action(1,b.address)!=0x3A ||
        b.action(1,b.address)!=7 || b.bus.index!=12) return false;
    b.prepare(1); b.action(2,b.address,b.value);
    if (b.bus.peek(0x6000)!=0x85) return false;
    b.prepare(2); b.action(1,b.address);
    if (b.bus.cartridge->bank!=2) return false;
    b.prepare(3); b.action(2,b.address);
    if (b.bus.cartridge->bank!=17) return false;
    b.prepare(4);
    if ((b.bus.peek(b.address)>>7)!=0) return false;
    b.action(2,b.address,b.value);
    if ((b.bus.peek(b.address)>>7)!=1) return false;
    CpuLab c;
    c.load(0); c.run(100);
    if (c.bus.palette[10]!=0x3A || c.bus.palette[11]!=7) return false;
    c.load(1); c.run(100);
    if(c.bus.peek(0x2100)!=15) return false;
    c.load(2); c.run(100);
    return c.bus.peek(0x2100)==42;
}
}

#include "debug6809.hpp"
#include <cwchar>
#include <stdexcept>
#include <utility>

namespace flo {
namespace {
std::wstring hex(int value, int width) {
    wchar_t out[16];
    std::swprintf(out,16,L"%0*X",width,static_cast<unsigned>(value));
    return out;
}
std::wstring addr(int n, int size) { return L"$"+hex(n,size); }
int signed8(int n) { return (n^128)-128; }
int signed16(int n) { return (n^32768)-32768; }
constexpr const wchar_t* branches[]={L"BRA",L"BRN",L"BHI",L"BLS",L"BCC",L"BCS",L"BNE",L"BEQ",
    L"BVC",L"BVS",L"BPL",L"BMI",L"BGE",L"BLT",L"BGT",L"BLE"};
constexpr const wchar_t* unary[]={L"NEG",nullptr,nullptr,L"COM",L"LSR",nullptr,L"ROR",L"ASR",
    L"ASL",L"ROL",L"DEC",nullptr,L"INC",L"TST",L"JMP",L"CLR"};
constexpr const wchar_t* groupA[]={L"SUBA",L"CMPA",L"SBCA",L"SUBD",L"ANDA",L"BITA",L"LDA",L"STA",
    L"EORA",L"ADCA",L"ORA",L"ADDA",L"CMPX",L"JSR",L"LDX",L"STX"};
constexpr const wchar_t* groupB[]={L"SUBB",L"CMPB",L"SBCB",L"ADDD",L"ANDB",L"BITB",L"LDB",L"STB",
    L"EORB",L"ADCB",L"ORB",L"ADDB",L"LDD",L"STD",L"LDU",L"STU"};

struct Decoder {
    Bus& bus;
    int start;
    int n{};
    int byte() { return bus.peek((start+n++)&65535); }
    int word() { const int high=byte(); return high*256+byte(); }
    Disassembly line(std::wstring text, const std::wstring& operand=L"") const {
        if (!operand.empty()) text+=L" "+operand;
        return {n,std::move(text)};
    }
    std::wstring indexed() {
        int p=byte();
        constexpr const wchar_t* registers[]={L"X",L"Y",L"U",L"S"};
        std::wstring r=registers[(p>>5)&3], out;
        if (!(p&128)) return std::to_wstring((p&15)-(p&16))+L","+r;
        switch (p&15) {
        case 0: out=L","+r+L"+"; break;
        case 1: out=L","+r+L"++"; break;
        case 2: out=L",-"+r; break;
        case 3: out=L",--"+r; break;
        case 4: out=L","+r; break;
        case 5: out=L"B,"+r; break;
        case 6: out=L"A,"+r; break;
        case 8: out=std::to_wstring(signed8(byte()))+L","+r; break;
        case 9: out=std::to_wstring(signed16(word()))+L","+r; break;
        case 11: out=L"D,"+r; break;
        case 12: { const int d=signed8(byte()); out=addr((start+n+d)&65535,4)+L",PCR"; break; }
        case 13: { const int d=signed16(word()); out=addr((start+n+d)&65535,4)+L",PCR"; break; }
        case 15: out=addr(word(),4); break;
        default: out=L"? "+addr(p,2); break;
        }
        return p&16 ? L"["+out+L"]" : out;
    }
    std::wstring operand(int mode,bool wide) {
        if (mode==0) return L"#"+(wide?addr(word(),4):addr(byte(),2));
        if (mode==1) return L"<"+addr(byte(),2);
        if (mode==2) return indexed();
        return addr(word(),4);
    }
    Disassembly unknown(int first) {
        // Keep the prefixed opcode together for undocumented instructions.
        std::wstring s=addr(first,2);
        if (n>1) s+=L","+addr(bus.peek((start+1)&65535),2);
        return line(L"FCB",s);
    }
    Disassembly relative(const wchar_t* name,bool wide) {
        const int offset=wide?signed16(word()):signed8(byte());
        return line(name,addr((start+n+offset)&65535,4));
    }
    Disassembly decode() {
        const int first=byte();
        const int page=first==0x10||first==0x11?first:0;
        const int op=page?byte():first;
        const int mode=(op>>4)&3, low=op&15;
        if (page) {
            if (page==0x10 && op>=0x21 && op<=0x2F) {
                const int offset=signed16(word());
                return line(L"L"+std::wstring(branches[low]),addr((start+n+offset)&65535,4));
            }
            if (op==0x3F) return line(page==0x10?L"SWI2":L"SWI3");
            if (op>=0x80 && op<0xC0 && low==3)
                return line(page==0x10?L"CMPD":L"CMPU",operand(mode,true));
            if (op>=0x80 && op<0xC0 && low==12)
                return line(page==0x10?L"CMPY":L"CMPS",operand(mode,true));
            if (page==0x10 && op>=0x80 && (low==14 || (low==15&&mode))) {
                const wchar_t* name=op>=0xC0 ? (low==14?L"LDS":L"STS") : (low==14?L"LDY":L"STY");
                return line(name,operand(mode,true));
            }
            return unknown(first);
        }
        if (op>=0x80) {
            if (op==0x8D) return relative(L"BSR",false);
            if (!mode && (low==7 || low==15 || (op>=0xC0&&low==13))) return unknown(first);
            return line((op<0xC0?groupA:groupB)[low],operand(mode,low==3||low>=12));
        }
        if (op<0x10 || (op>=0x40&&op<0x80)) {
            if (!unary[low] || (low==14 && op>=0x40&&op<0x60)) return unknown(first);
            if (op>=0x40&&op<0x60)
                return line(std::wstring(unary[low])+(op<0x50?L"A":L"B"));
            return line(unary[low],operand(op<0x10?1:op<0x70?2:3,false));
        }
        if (op>=0x20&&op<=0x2F) return relative(branches[low],false);
        if (op>=0x30&&op<=0x33) {
            constexpr const wchar_t* names[]={L"LEAX",L"LEAY",L"LEAS",L"LEAU"};
            return line(names[op-0x30],indexed());
        }
        if (op>=0x34&&op<=0x37) {
            constexpr const wchar_t* names[]={L"PSHS",L"PULS",L"PSHU",L"PULU"};
            const int mask=byte();
            constexpr const wchar_t* regs[]={L"CC",L"A",L"B",L"DP",L"X",L"Y",L"U",L"PC"};
            std::wstring arguments;
            for (int bit=0;bit<8;++bit) if(mask&(1<<bit)) {
                if (!arguments.empty()) arguments+=L",";
                arguments+=(bit==6&&op>=0x36)?L"S":regs[bit];
            }
            return line(names[op-0x34],arguments.empty()?L"#$00":arguments);
        }
        switch(op) {
        case 0x12: return line(L"NOP");
        case 0x13: return line(L"SYNC");
        case 0x16: return relative(L"LBRA",true);
        case 0x17: return relative(L"LBSR",true);
        case 0x19: return line(L"DAA");
        case 0x1A: return line(L"ORCC",operand(0,false));
        case 0x1C: return line(L"ANDCC",operand(0,false));
        case 0x1D: return line(L"SEX");
        case 0x1E: case 0x1F: {
            constexpr const wchar_t* regs[]={L"D",L"X",L"Y",L"U",L"S",L"PC",L"?",L"?",
                L"A",L"B",L"CC",L"DP",L"?",L"?",L"?",L"?"};
            const int p=byte();
            return line(op==0x1E?L"EXG":L"TFR",std::wstring(regs[p>>4])+L","+regs[p&15]);
        }
        case 0x39: return line(L"RTS");
        case 0x3A: return line(L"ABX");
        case 0x3B: return line(L"RTI");
        case 0x3C: return line(L"CWAI",operand(0,false));
        case 0x3D: return line(L"MUL");
        case 0x3F: return line(L"SWI");
        default: return unknown(first);
        }
    }
};
}
Disassembly disassemble(Bus& bus,int address) { return Decoder{bus,address&65535}.decode(); }
bool runToAddress(Machine& machine,int address,std::size_t limit) {
    if (address<0 || address>65535) throw std::invalid_argument("Indirizzo PC non valido");
    while (machine.cpu.pc!=address && limit>0) {
        --limit;
        machine.cpu.step();
    }
    return machine.cpu.pc==address;
}
bool testDebuggerCore() {
    Machine m;
    m.loadProgram({0x86,0x2a,0x10,0x8e,0x12,0x34,0xa6,0x88,0xfe,0x26,0xf5,0x8d,0xf3},0x3000);
    const auto cycles=m.bus.cycles;
    const auto check=[&](int a,int length,const wchar_t* expected) {
        const auto d=disassemble(m.bus,a);
        return d.length==length && d.text==expected;
    };
    if (!check(0x3000,2,L"LDA #$2A") || !check(0x3002,4,L"LDY #$1234") ||
        !check(0x3006,3,L"LDA -2,X") || !check(0x3009,2,L"BNE $3000") ||
        !check(0x300b,2,L"BSR $3000") || m.bus.cycles!=cycles) return false;
    if (!runToAddress(m,0x3006,2) || m.cpu.a!=0x2a || m.cpu.y!=0x1234) return false;
    m.loadProgram({0x20,0xfe},0x3200);
    return !runToAddress(m,0x3201,4) && m.cpu.pc==0x3200;
}
}

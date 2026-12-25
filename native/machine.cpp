#include "machine.hpp"
#include "display.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <utility>
namespace flo {
bool hasPc128ResetVectors(const Bytes& data) {
    if(data.size()!=65536) return false;
    for(unsigned bank=0;bank<2;++bank) {
        const auto base=bank*16384;
        const unsigned reset=(unsigned(data[base+16382])<<8)|data[base+16383];
        if(reset<0xf000 || reset>=0xfff0) return false;
        const auto entry=data.begin()+base+reset-0xc000;
        if(std::all_of(entry,entry+4,[](auto x){return x==0xff;}) ||
           std::all_of(entry,entry+4,[](auto x){return x==0;})) return false;
    }
    return true;
}
bool isOpenPc128Rom(const Bytes& data) {
    if(!hasPc128ResetVectors(data)) return false;
    constexpr char magic[]="PC128OPN";
    for(unsigned bank=0;bank<4;++bank) {
        const auto start=data.begin()+bank*16384;
        if(!std::equal(magic,magic+8,start) || start[8]!=bank) return false;
    }
    return true;
}
bool hasOpenPc128V1Menu(const Bytes& data) {
    constexpr std::string_view tag="PC128 BASIC 1.0";
    return isOpenPc128Rom(data) && std::equal(tag.begin(),tag.end(),data.begin()+16);
}
Bytes readFile(const std::filesystem::path& path, std::size_t limit) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if (!in) throw std::runtime_error("Impossibile aprire il file");
    const auto length=in.tellg();
    if (length<=0 || std::uintmax_t(length)>limit) throw std::runtime_error("Dimensione file non valida");
    Bytes data(static_cast<std::size_t>(length));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(data.data()),length)) throw std::runtime_error("File incompleto");
    return data;
}
Machine::Machine() { setupDemo(); }
void Machine::reset(Bytes firmware, Model model) {
    if (bus.tapeRecorder) throw std::runtime_error("Ferma la registrazione");
    if (!firmware.empty() && firmware.size()!=65536) throw std::runtime_error("La ROM deve essere da 64 KiB");
    const int psgAddress=bus.psg.address;
    bus=Bus{}; bus.psg.select(psgAddress);
    bus.firmware=std::move(firmware);
    bus.model=model;
    cpu.powerOn();
    if (bus.firmware.empty()) setupDemo();
}
void Machine::runFrame() {
    const auto current=bus.frames;
    while (bus.frames==current) cpu.step();
}
void Machine::loadProgram(const Bytes& data,int addr) {
    if (addr<0x2000 || addr>=0xA000 || data.empty() || data.size()>std::size_t(0xA000-addr))
        throw std::runtime_error("Programma fuori dalla RAM utente");
    for (auto v:data) bus.write(addr++,v);
    cpu.pc=addr-static_cast<int>(data.size());
    cpu.wait=Cpu::Wait::running;
}
void Machine::setupDemo() {
    cpu.pc=8192; cpu.dp=95;
    Bytes code;
    int cycles=0;
    auto emit=[&](int cost,std::initializer_list<std::uint8_t> v){
        code.insert(code.end(),v); cycles+=cost;
    };
    auto pad=[&](int target) {
        while (target-cycles>=13) emit(11,{0x3D});
        if ((target-cycles)&1) emit(3,{0x20,0});
        while (cycles<target) emit(2,{0x12});
    };
    emit(25,{12,0,150,0,132,8,72,72,72,138,128,183,167,221});
    emit(22,{150,0,68,68,68,68,139,64,198,0,31,1});
    for (int row=0;row<156;++row) { pad(64+row*128); emit(11,{166,128,183,167,205}); }
    pad(frameCycles-5);
    const auto delta=static_cast<std::uint16_t>(-static_cast<int>(code.size())-3);
    emit(5,{22,static_cast<std::uint8_t>(delta>>8),static_cast<std::uint8_t>(delta&255)});
    for (std::size_t i=0;i<code.size();++i) bus.write(8192+i,code[i]);
    constexpr int frequency[]={5,8,10,12,9,8,6,8,5,8,10,15,12,10,8,6};
    for (int page=0;page<16;++page) for (int row=0;row<156;++row)
        bus.write(16384+page*256+row,16+(78-std::abs(row*frequency[page]%156-78))*31/78);
    bus.write(0xA7CD,63); bus.write(0xA7CF,4); bus.write(0xA7DC,123);
    bus.write(0xA7DD,128); bus.write(0xA7E4,1);
    while (bus.phase) bus.idle();
    bus.frames=0; runFrame();
    constexpr int colors[]={274,549,1078,1880,2904,3960,4007,4056,4092,257,291,582,872,1451,2541,4078};
    for (int i=0;i<16;++i) {
        bus.palette[i*2]=(colors[i]&240)|(colors[i]>>8);
        bus.palette[i*2+1]=colors[i]&15;
    }
    static constexpr std::uint8_t rle[]={
#include "sunset.inc"
    };
    int out=0;
    for (std::size_t i=0;i<sizeof rle;i+=2)
        for (int n=0;n<rle[i];++n,++out) bus.ram[32768+(out/8000)*8192+out%8000]=rle[i+1];
    bus.mode=123;
}
void Machine::render(std::uint32_t* out,PaletteProfile profile) const {
    std::uint32_t colors[16];
    for (int i=0;i<16;++i) colors[i]=paletteRgb(bus,i,profile);
    const int base=(bus.sys2>>6)*16384;
    for (int i=0;i<8000;++i) {
        const int a=bus.ram[base+i], b=bus.ram[base+8192+i];
        if (bus.mode==123) {
            for (int index:{a>>4,a&15,b>>4,b&15}) for (int n=0;n<4;++n) *out++=colors[index];
        } else if (bus.mode==42) {
            for (int byte:{a,b}) for (int bit=7;bit>=0;--bit) *out++=colors[(byte>>bit)&1];
        } else {
            for (int bit=7;bit>=0;--bit) {
                const int form=(a>>bit)&1, attr=(b>>bit)&1;
                const int index=bus.mode==33?2*form+attr:bus.mode==36?form:bus.mode==37?2*attr:
                       bus.mode==38?(form?form:attr*2):(form?b>>4:b&15);
                *out++=colors[index]; *out++=colors[index];
            }
        }
    }
}
static std::vector<Bytes> tapeBlocks(const Bytes& data) {
    if (data.size()>1000000) throw std::runtime_error("Cassetta oltre 1 MB");
    std::vector<Bytes> blocks;
    std::size_t p=0;
    bool extended=false;
    while (p<data.size()) {
        if (p+4<=data.size() && std::equal(data.begin()+p,data.begin()+p+4,"DCMO"))
            p+=(p+5<=data.size() && data[p+4]=='T')?6:5;
        if (p<data.size() && data[p]==0xDC) ++p;
        while (p<data.size() && data[p]==1) ++p;
        if (p>=data.size()) break;
        if (p+4>data.size() || data[p]!=0x3c || data[p+1]!=0x5a)
            throw std::runtime_error("Blocco MO non valido");
        const int kind=data[p+2], size=data[p+3];
        if (blocks.empty() || (kind==0&&blocks.back()[2]==255)) extended=kind==0&&size==15;
        const auto end=p+4+(size?size:256)-(extended?0:1);
        if ((kind!=0&&kind!=1&&kind!=255) || end>data.size() || end<p+5 || blocks.size()>=4096)
            throw std::runtime_error("Lunghezza o tipo di blocco K7 errati");
        if (std::accumulate(data.begin()+p+4,data.begin()+end,0)&255) {
            // Some physical-format images have an opaque custom FF FF stream
            // between a valid EOF and a fresh, checksummed file header. Keep
            // every raw byte; do not pretend its payload has a Thomson checksum.
            if (kind!=255 || size!=255 || blocks.empty() || blocks.back()[2]!=255 || blocks.back()[3]!=2)
                throw std::runtime_error("Checksum K7 errato");
            std::size_t next=data.size();
            for (std::size_t i=p+5;i+13<data.size();++i) {
                if(data[i]!=0xDC)continue;
                std::size_t h=i+1;
                while(h<data.size()&&data[h]==1)++h;
                if(h-i-1<8||h+4>data.size()||data[h]!=0x3c||data[h+1]!=0x5a||data[h+2]!=0)continue;
                const int len=data[h+3];
                const auto e=h+4+(len?len:256)-(len==15?0:1);
                if(e<=data.size()&&e>=h+5&&!(std::accumulate(data.begin()+h+4,data.begin()+e,0)&255)){next=i;break;}
            }
            if(next==data.size()||next-p<5)throw std::runtime_error("Blocco K7 grezzo: intestazione successiva non riconosciuta");
            blocks.emplace_back(data.begin()+p,data.begin()+next);p=next;continue;
        }
        blocks.emplace_back(data.begin()+p,data.begin()+end);
        p=end;
    }
    if (blocks.empty()) throw std::runtime_error("Nessun blocco MO");
    return blocks;
}
static bool firstBlockIsBin(const std::vector<Bytes>& blocks) {
    return !blocks.empty() && blocks.front().size()>=16 && blocks.front()[2]==0 && blocks.front()[15]==2;
}
std::wstring Machine::tapeBootCommand() const {
    return firstBlockIsBin(tapeBlocks(bus.tapeData)) ? L"LOADM\"CASS:\",,R\n" : L"RUN\"CASS:\"\n";
}
bool Machine::loadTape(const Bytes& input,bool direct,bool allowSequentialFallback) {
    if (bus.tapeRecorder) throw std::runtime_error("Ferma la registrazione");
    if (input.size()>wavCassetteLimit) throw std::runtime_error("Cassetta oltre 32 MB");
    Bytes decoded;
    const bool wav=isWavCassette(input);
    if (wav) decoded=cassetteFromWav(input);
    const auto& data=wav?decoded:input;
    const auto blocks=tapeBlocks(data);
    if (direct && firstBlockIsBin(blocks)) {
        const auto firstEof=std::find_if(blocks.begin(),blocks.end(),[](const auto& b){return b[2]==255;});
        if (firstEof!=blocks.end() && std::next(firstEof)!=blocks.end()) {
            if (!allowSequentialFallback || bus.firmware.empty())
                throw std::runtime_error("Cassetta BIN multistadio: usa Avvia nastro in BASIC 1.0 con ROM PC128/MO6");
            // The guest loader needs all the data after the first EOF and motor timing.
            direct=false;
        }
    }
    const bool fast=!bus.firmware.empty();
    Bytes wave;
    int level=0;
    auto gap=[&](int count){ for (int i=0;i<count;++i) wave.insert(wave.end(),{
        std::uint8_t(level),std::uint8_t(level),std::uint8_t(1-level),std::uint8_t(1-level)}); };
    auto encode=[&](int value){
        for (int shift=7;shift>=0;--shift) {
            wave.push_back(level); level^=(value>>shift)&1; wave.push_back(level); level^=1;
        }
    };
    for (const auto& block:blocks) {
        gap(block[2]==1?150:600);
        for (int t=0;t<(fast?16:10);++t) encode(1);
        for (int v:block) encode(v);
        if (fast && block[2]!=1) gap(900);
        if (wave.size()>16000000) throw std::runtime_error("Durata nastro eccessiva");
    }
    if (direct) {
        if (!firstBlockIsBin(blocks) || blocks.back()[2]!=255)
            throw std::runtime_error("Avvio diretto disponibile per BIN MO");
        Bytes payload;
        for (const auto& b:blocks) {
            if (b[2]==255) break;
            if (b[2]==1) payload.insert(payload.end(),b.begin()+4,b.end()-1);
        }
        std::vector<std::pair<int,Bytes>> program;
        int entry=-1;
        for (std::size_t i=0;i+5<=payload.size();) {
            const int kind=payload[i], size=payload[i+1]*256+payload[i+2], addr=payload[i+3]*256+payload[i+4];
            i+=5;
            if (kind==255 && size==0 && std::any_of(program.begin(),program.end(),[&](const auto& b) {
                return b.first<=addr && addr<b.first+static_cast<int>(b.second.size());
            })) { entry=addr; break; }
            if (kind || !size || i+size>payload.size() || addr<8192 || addr+size>40960) break;
            program.emplace_back(addr,Bytes(payload.begin()+i,payload.begin()+i+size));
            i+=size;
        }
        if (entry<0) throw std::runtime_error("Segmenti BIN non eseguibili");
        if (bus.disk && bus.disk->dirty) throw std::runtime_error("Esporta prima il floppy modificato");
        auto rom=std::move(bus.firmware);
        const auto model=bus.model;
        const int psgAddress=bus.psg.address;
        bus=Bus{}; bus.psg.select(psgAddress); bus.model=model; bus.firmware=std::move(rom); cpu.powerOn();
        if (fast) {
            while (bus.frames<165) {
                bus.keys[7]=bus.frames>=83 && bus.frames<89?16:0; runFrame();
            }
            cpu.dp=32; cpu.cc=80;
        }
        cpu.s=0x5fff;
        for (const auto& b:program) loadProgram(b.second,b.first);
        cpu.pc=entry; bus.frames=0; bus.directTape=true;
    }
    bus.wave=std::move(wave); bus.tapeData=data; bus.position=0; bus.playing=false;
    bus.directTape=direct;
    return direct;
}
void Machine::startTapeRecording() {
    if (bus.tapeRecorder) throw std::runtime_error("Registrazione in corso");
    bus.playing=false;
    bus.tapeRecorder.emplace(!bus.firmware.empty(),bus.cycles,(bus.ports[0].pins() & 64)!=0);
}
void Machine::stopTape() {
    bus.playing=false;
    if (bus.tapeRecorder) {
        auto recorder=std::move(*bus.tapeRecorder);
        bus.tapeRecorder.reset();
        loadTape(recorder.finish(),false);
    }
}
const Bytes& Machine::exportTape() {
    if (bus.tapeRecorder) stopTape();
    if (bus.tapeData.empty()) throw std::runtime_error("Nessuna cassetta inserita");
    return bus.tapeData;
}
Bytes Machine::exportTapeWav() {
    exportTape();
    return cassetteToWav(bus.wave,!bus.firmware.empty());
}

}

#include "bus.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>
namespace flo {
int Port::read(int external, bool effects) {
    if (!(control & 4)) return ddr;
    if (effects) pending = 0;
    return pins() | (external & ~ddr);
}
void Port::write(int value) {
    if (control & 4) latch = value;
    else ddr = value;
}
Cartridge::Cartridge(Bytes bytes, CartKind type) : data(std::move(bytes)), kind(type) {
    const auto size = data.size();
    originalSize = size;
    if (kind == CartKind::standard ? (size < 33 || size > 65536 || (size > 16384 && size % 16384))
                                   : size != 524288)
        throw std::runtime_error("Dimensione della cartuccia non valida");
    banks = static_cast<int>((size + 16383) / 16384);
    data.resize(banks * 16384, 255);
}
int Cartridge::read(int address, bool effects, int legacyBank) {
    const int selected = legacyBank < 0 ? bank : legacyBank;
    int i = kind == CartKind::flash ? address & 16383 : address - 0xB000;
    if (kind == CartKind::standard && banks > 1 && legacyBank < 0 && address >= 0xBFFC && address <= 0xBFFF) {
        i = 0x3FFC + (address & 3);
        if (effects) bank = (address & 3) % banks;
    }
    return data[selected * 16384 + i];
}
Disk::Disk(Bytes bytes, Bytes controller, bool write)
    : data(std::move(bytes)), expansion(std::move(controller)), writable(write) {
    if (expansion.size() != 1984) throw std::runtime_error("Il controller floppy deve essere da 1984 byte");
    constexpr std::string_view sap = "\x01SYSTEME D'ARCHIVAGE PUKALL S.A.P.";
    if (data.size() >= sap.size() && std::equal(sap.begin(), sap.end(), data.begin())) {
        if (data.size() < 66 || (data.size()-66) % 262) throw std::runtime_error("Formato SAP non valido");
        const auto count = (data.size()-66)/262;
        if (count != 640 && count != 1280) throw std::runtime_error("Formato SAP non supportato");
        Bytes decoded(count*256), seen(count);
        for (std::size_t p=66; p<data.size(); p+=262) {
            const int track=data[p+2], sector=data[p+3], i=track*16+sector-1;
            if (data[p] || data[p+1] || sector<1 || sector>16 || std::size_t(i)>=count || seen[i])
                throw std::runtime_error("Settore SAP non valido");
            seen[i]=1;
            int crc=65535;
            for (int j=0; j<260; ++j) {
                const int b=data[p+j] ^ (j>=4 ? 179 : 0);
                if (j>=4) decoded[i*256+j-4]=b;
                crc ^= b;
                for (int k=0;k<8;++k) crc=(crc>>1) ^ (crc&1 ? 0x8408 : 0);
            }
            if (crc != (data[p+260]*256+data[p+261])) throw std::runtime_error("CRC SAP errato");
        }
        data=std::move(decoded);
    }
    if (data.size()!=163840 && data.size()!=327680 && data.size()!=655360 && data.size()!=1310720)
        throw std::runtime_error("Dimensione del floppy non valida");
    side=std::min<int>(data.size(),327680);
    expansion[4]=0x39;
}
void AudioMixer::tick(int dac, int buzzer, int tape, double psg) {
    samplePhase += sampleRate;
    if (samplePhase < clockRate) return;
    samplePhase -= clockRate;
    const double level = dac * 0.018 + buzzer * 0.36 + tape * tapeLevel + psg;
    dc += (level - dc) * 0.004;
    if (pcm.size() >= sampleRate) return;
    const double sample = std::clamp((level - dc) * volume * 32767.0, -32768.0, 32767.0);
    // Python round() resolves halfway cases to the even integer.
    const auto floor = static_cast<int>(std::floor(sample));
    const double fraction = sample - floor;
    pcm.push_back(static_cast<std::int16_t>(floor + (fraction > 0.5 || (fraction == 0.5 && floor % 2))));
}
void Bus::idle() {
    ++cycles;
    if(psg.address)psg.tick();
    if (tapeRecorder) tapeRecorder->sample(cycles,(ports[0].pins() & 64)!=0);
    if (audio.enabled)
        audio.tick((ports[0].pins() & 4) ? 0 : (ports[3].pins() & 63), ports[1].pins() & 1, signal, psg.level());
    if (++phase == frameCycles) { phase=0; ++frames; ports[1].pending=128; }
    // PLAY engages the deck; the 6821 CA2 system output controls the motor.
    // CA2 configured as static low (CRA bits 5:3 = 110) starts the MO cassette.
    // Never consume tape while the guest has turned the motor off.
    if (playing && tapeMotorOn()) {
        const auto pulse=tapePulse();
        ++position;
        playing=pulse < wave.size();
        signal=playing ? wave[pulse] : 0;
    } else signal=0;
}
int Bus::ramOffset(int address) const {
    if (address < 0x2000) return address + ((ports[0].pins() & 1) ? 0 : 8192);
    if (address < 0x6000) return 0x4000 + (address & 0x3FFF);
    return ((sys1 & 16) ? (page & 7) * 16384 : 0) + (address & 0x3FFF);
}
bool Bus::legacyCart() const { return !(sys1 & 64) && (legacy & 4) && cartridge && cartridge->banks==4; }
int Bus::cartOffset(int address, bool writing) const {
    int bank;
    if (sys1 & 64) {
        if (!(cart & 32) || (writing && !(cart & 64))) return -1;
        bank=cart & 7;
    } else {
        if (legacyCart() || !(legacy & 4) || (writing && !(legacy & 8))) return -1;
        bank=4 | (legacy & 3);
    }
    return bank*16384+(address & 0x3FFF);
}
static bool pia(int addr) { return (addr>=0xC0 && addr<=0xC3) || (addr>=0xCC && addr<=0xCF); }
int Bus::portRead(int addr, bool effects) {
    if (pia(addr)) {
        auto& p=ports[(addr & 1)+(addr>=0xCC ? 2 : 0)];
        if (addr & 2) return p.control | p.pending;
        int external=addr==0xCC ? directions : buttons;
        if (addr==0xC0) external=0x7D | (signal<<7);
        else if (addr==0xC1) {
            const int pins=p.pins();
            const int row=model==Model::mo5nr || ((ports[0].pins() | ~ports[0].ddr)&8) ? (pins>>1)&7 : 8;
            external=keys[row] & (1<<((pins>>4)&7)) ? 0 : 128;
        }
        return p.read(external,effects);
    }
    switch(addr) {
    case 0xDA: { const int v=palette[index]; if (effects) index=(index+1)&31; return v; }
    case 0xDB: return index;
    case 0xDC: case 0xDD: return 0;
    case 0xE4: return pen ? 0 : sys2 & 240;
    case 0xE5: return pen ? 0 : page & 31;
    case 0xE6: return pen ? 0 : cart;
    case 0xE7: {
        const int tick=(phase-(47*64+7)+frameCycles)%frameCycles;
        const bool active=tick<199*64+40;
        return (active?128:0) | (active&&!pen?64:0) | (tick%64<=40?32:0) | pen;
    }
    default: return 255;
    }
}
void Bus::portWrite(int addr,int value) {
    if(addr==0xfe||addr==0xff){psg.write(addr,value);return;}
    if (pia(addr)) {
        auto& p=ports[(addr&1)+(addr>=0xCC?2:0)];
        if (addr&2) p.control=value&63; else p.write(value);
        return;
    }
    switch(addr) {
    case 0xCB: legacy=value; break;
    case 0xDA: palette[index]=value; index=(index+1)&31; break;
    case 0xDB: index=value&31; break;
    case 0xDC: mode=value&127; break;
    case 0xDD: sys2=value; break;
    case 0xE4: pen=value&1; break;
    case 0xE5: if (sys1&16) page=value; break;
    case 0xE6: cart=value; break;
    case 0xE7: sys1=value; break;
    }
}
int Bus::peek(int addr,bool effects) {
    addr &= 65535;
    if (addr<0xA000) return ram[ramOffset(addr)];
    if (addr<0xB000) {
        if (disk && addr<0xA7C0) return disk->expansion[addr-0xA000];
        if (addr>=0xA7C0 && addr<=0xA7FF) return portRead(addr&255,effects);
        return 255;
    }
    const int base=(ports[0].pins() | ~ports[0].ddr)&32 ? 0x4000 : 0;
    if (addr>=0xF000) return firmware.empty()?255:firmware[base+addr-0xC000];
    const int offset=cartOffset(addr);
    if (offset>=0) return ram[offset];
    if (legacyCart()) return cartridge->read(addr,effects,legacy&3);
    if (cartridge && !(sys2&32)) return cartridge->read(addr,effects);
    if (!firmware.empty() && (sys2&32)) {
        if (sys2&16) return firmware[0x8000+base+addr-0xB000];
        if (addr>=0xC000) return firmware[base+addr-0xC000];
    }
    return 255;
}
int Bus::read(int addr) { const int v=peek(addr,true); idle(); return v; }
void Bus::write(int addr,int value) {
    addr &= 65535; value &= 255;
    if (addr<0xA000) ram[ramOffset(addr)]=value;
    else if (addr>=0xA7C0 && addr<=0xA7FF) portWrite(addr&255,value);
    else if (addr>=0xB000 && addr<0xF000) {
        const int offset=cartOffset(addr,true);
        if (offset>=0) ram[offset]=value;
        else if (cartridge && cartridge->kind==CartKind::standard && !legacyCart() && !(sys2&32) && addr<=0xCFFF)
            cartridge->bank=(addr&3)%cartridge->banks;
    } else if (addr>=0xFFE0 && cartridge && cartridge->kind!=CartKind::standard) cartridge->bank=addr-0xFFE0;
    idle();
}
void Bus::serviceDisk(int& cc) {
    const int command=peek(0x2048), drive=peek(0x2049);
    const int track=peek(0x204A)*256+peek(0x204B), sector=peek(0x204C);
    const int pointer=peek(0x204F)*256+peek(0x2050);
    const int offset=drive*disk->side+track*4096+(sector-1)*256;
    int error=0;
    if (std::size_t(drive*disk->side)>=disk->data.size()) error=52;
    else if (command==1) write(0x204B,0);
    else if (track*4096>=disk->side || sector<1 || sector>16) error=8;
    else if (command==2) for (int i=0;i<256;++i) write(pointer+i,disk->data[offset+i]);
    else if (command==8) {
        if (!disk->writable) error=1;
        else { for (int i=0;i<256;++i) disk->data[offset+i]=read(pointer+i); disk->dirty=true; }
    } else if (command!=4 && command!=16) error=8;
    write(0x204E,error);
    cc=(cc&254) | (error!=0);
}
}

#include "desktop_tools.hpp"
#include "labs_core.hpp"

#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace flo {
struct RewindHistory::Snapshot {
    Cpu cpu;
    std::array<std::uint8_t, 128 * 1024> ram;
    std::array<std::uint8_t, 32> palette;
    std::array<Port, 4> ports;
    std::array<int, 9> keys;
    std::uint64_t cycles, frames, position;
    int phase,index,sys1,sys2,cart,legacy,page,mode,pen,signal,directions,buttons;
    int bank, samplePhase;
    double dc;
    Sn76489 psg;
    bool playing;
    explicit Snapshot(Machine& m): cpu(m.cpu),ram(m.bus.ram),palette(m.bus.palette),ports(m.bus.ports),
        keys(m.bus.keys),cycles(m.bus.cycles),frames(m.bus.frames),position(m.bus.position),
        phase(m.bus.phase),index(m.bus.index),sys1(m.bus.sys1),sys2(m.bus.sys2),cart(m.bus.cart),
        legacy(m.bus.legacy),page(m.bus.page),mode(m.bus.mode),pen(m.bus.pen),signal(m.bus.signal),
        directions(m.bus.directions),buttons(m.bus.buttons),bank(m.bus.cartridge?m.bus.cartridge->bank:0),
        samplePhase(m.bus.audio.samplePhase),dc(m.bus.audio.dc),psg(m.bus.psg),playing(m.bus.playing) {}
    void apply(Machine& m) const {
        auto& c=m.cpu;
        std::tie(c.a,c.b,c.x,c.y,c.s,c.u,c.pc,c.dp,c.cc,c.start,c.code,c.irq,c.firq,c.armed,
                 c.nmiLine,c.pendingNmi,c.wait,c.strictIllegal)=
            std::tie(cpu.a,cpu.b,cpu.x,cpu.y,cpu.s,cpu.u,cpu.pc,cpu.dp,cpu.cc,cpu.start,cpu.code,cpu.irq,
                     cpu.firq,cpu.armed,cpu.nmiLine,cpu.pendingNmi,cpu.wait,cpu.strictIllegal);
        auto& b=m.bus;
        std::tie(b.ram,b.palette,b.ports,b.keys,b.cycles,b.frames,b.position,b.phase,b.index,b.sys1,b.sys2,
                 b.cart,b.legacy,b.page,b.mode,b.pen,b.signal,b.directions,b.buttons,b.audio.samplePhase,
                 b.audio.dc,b.playing)=
            std::tie(ram,palette,ports,keys,cycles,frames,position,phase,index,sys1,sys2,cart,legacy,page,
                     mode,pen,signal,directions,buttons,samplePhase,dc,playing);
        if (b.cartridge) b.cartridge->bank=bank;
        b.psg=psg;
        b.audio.pcm.clear();
    }
};
RewindHistory::RewindHistory()=default;
RewindHistory::~RewindHistory()=default;
void RewindHistory::clear() { snapshots.clear(); }
void RewindHistory::capture(Machine& m) {
    auto& b=m.bus;
    if (b.disk) { clear(); return; }
    if (!snapshots.empty() && (b.frames<snapshots.back()->frames || b.cycles<snapshots.back()->cycles))
        clear();
    if (b.frames%5 || (!snapshots.empty() && b.frames==snapshots.back()->frames)) return;
    if (snapshots.size()>=100) snapshots.pop_front();
    snapshots.emplace_back(std::make_unique<Snapshot>(m));
}
bool RewindHistory::back(Machine& m,unsigned frames) {
    if (m.bus.disk) { clear(); return false; }
    if (snapshots.empty() || !frames || m.bus.frames<=snapshots.front()->frames) return false;
    const auto target=m.bus.frames>frames?m.bus.frames-frames:0;
    while (snapshots.size()>1 && snapshots.back()->frames>target) snapshots.pop_back();
    snapshots.back()->apply(m);
    snapshots.pop_back();
    return true;
}

void KeyPaste::enqueue(Model model,std::wstring_view text) {
    if (text.empty()) throw std::runtime_error("Appunti senza testo.");
    if (text.size()>8192) throw std::runtime_error("Massimo 8192 caratteri.");
    const auto mapped=lab::mapText(model,std::wstring(text));
    std::deque<Key> added;
    for (const auto& key:mapped) {
        for (int n=0;n<5;++n) added.push_back({key.row,key.column,key.shift});
        for (int n=0;n<4;++n) added.push_back({-1,0,false});
    }
    if (pending.size()+added.size()>8192*9) throw std::runtime_error("Coda di tastiera piena.");
    pending.insert(pending.end(),added.begin(),added.end());
}
bool KeyPaste::advance(Bus& bus) {
    if (pending.empty()) return false;
    const auto key=pending.front();
    pending.pop_front();
    bus.keys.fill(0);
    if (key.row>=0) {
        bus.keys[key.row]=1<<key.column;
        if (key.shift) bus.keys[0]|=1<<7;
    }
    return true;
}
bool testDesktopTools() {
    Machine m;
    KeyPaste paste;
    paste.enqueue(Model::pc128,L"a!\r\n");
    for (int i=0;i<27;++i) {
        if (!paste.advance(m.bus)) return false;
        const int row=i<9?3:i<18?7:4, bit=i<9?32:i<18?32:64;
        if (m.bus.keys[row]!=(i%9<5?bit:0)) return false;
        if (m.bus.keys[0]!=(i>=9&&i<14?128:0)) return false;
    }
    if (paste.advance(m.bus)) return false;
    try {
        paste.enqueue(Model::pc128,L"A\u03a9");
        return false;
    } catch (const std::invalid_argument&) {}
    if (paste.advance(m.bus)) return false;
    RewindHistory history;
    while (m.bus.frames<10) m.runFrame();
    m.bus.ram[100]=17;
    const auto cycles=m.bus.cycles;
    const int pc=m.cpu.pc;
    history.capture(m);
    for (int i=0;i<5;++i) m.runFrame();
    m.bus.ram[100]=88;
    history.capture(m);
    for (int i=0;i<4;++i) m.runFrame();
    if (!history.back(m,5) || m.bus.frames!=10 || m.bus.cycles!=cycles ||
        m.cpu.pc!=pc || m.bus.ram[100]!=17 || history.back(m,5))
        return false;
    return true;
}
}

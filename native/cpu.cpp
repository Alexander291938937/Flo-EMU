// Native port of flo_emu/cpu.py: Motorola 6809E and bus-cycle timing.
#include "cpu.hpp"
#include <stdexcept>
#include <string>
namespace flo {
namespace {
constexpr int E=128, F=64, H=32, I=16, N=8, Z=4, V=2, C=1, NZV=N|Z|V, NZVC=NZV|C;
namespace vectors { constexpr int swi3=65522, swi2=65524, firq=65526, irq=65528, swi=65530, nmi=65532, reset=65534; }
int signed8(int n) { return (n ^ 128) - 128; }
int nz8(int n) { return (n & 128 ? N : 0) | (n & 255 ? 0 : Z); }
int nz16(int n) { return (n & 32768 ? N : 0) | (n & 65535 ? 0 : Z); }
constexpr unsigned char baseCycles[256] = {
    6, 0, 0, 6, 6, 0, 6, 6, 6, 6, 6, 0, 6, 6, 3, 6,
    0, 0, 2, 4, 0, 0, 5, 9, 0, 2, 3, 0, 3, 2, 8, 6,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 5, 5, 5, 5, 0, 5, 3, 6, 20, 11, 0, 19,
    2, 0, 0, 2, 2, 0, 2, 2, 2, 2, 2, 0, 2, 2, 0, 2,
    2, 0, 0, 2, 2, 0, 2, 2, 2, 2, 2, 0, 2, 2, 0, 2,
    6, 0, 0, 6, 6, 0, 6, 6, 6, 6, 6, 0, 6, 6, 3, 6,
    7, 0, 0, 7, 7, 0, 7, 7, 7, 7, 7, 0, 7, 7, 4, 7,
    2, 2, 2, 4, 2, 2, 2, 0, 2, 2, 2, 2, 4, 7, 3, 0,
    4, 4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 6, 7, 5, 5,
    4, 4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 6, 7, 5, 5,
    5, 5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 5, 7, 8, 6, 6,
    2, 2, 2, 4, 2, 2, 2, 0, 2, 2, 2, 2, 3, 0, 3, 0,
    4, 4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,
    4, 4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,
    5, 5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6,
};
constexpr unsigned char page10Cycles[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 20,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1,
};
constexpr unsigned char page11Cycles[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 20,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
}

void Cpu::setNmi(bool asserted) {
    if (((asserted && (!nmiLine)) && armed)) {
        pendingNmi = true;
    }
    nmiLine = asserted;
}

int Cpu::reset() {
    std::uint64_t before{};
    a = b = x = y = s = u = dp = 0;
    cc = (I | F);
    nmiLine = pendingNmi = armed = false;
    wait = Wait::running;
    before = bus.cycles;
    dead(3);
    vector(vectors::reset);
    return (bus.cycles - before);
}

int Cpu::fetch() {
    int n{};
    n = bus.read(pc);
    pc = ((pc + 1) & 65535);
    return n;
}

int Cpu::word() {
    const int high = fetch();
    return (high << 8) | fetch();
}

int Cpu::read16(int a) {
    const int high = bus.read(a);
    return (high << 8) | bus.read((a + 1) & 65535);
}

void Cpu::write16(int a, int value) {
    bus.write(a, (value >> 8));
    bus.write(((a + 1) & 65535), (value & 255));
}

void Cpu::dead(int count) {
    for (int repeat = 0; repeat < count; ++repeat) {
        bus.read(65535);
    }
}

void Cpu::prefetch() {
    bus.read(pc);
}

void Cpu::vector(int a) {
    dead();
    pc = read16(a);
    dead();
}

void Cpu::interrupt(int vectorAddress) {
    int fast{};
    if ((vectorAddress == vectors::nmi)) {
        pendingNmi = false;
    }
    if ((wait != Wait::cwai)) {
        prefetch();
        prefetch();
        dead();
        fast = (vectorAddress == vectors::firq);
        cc = (fast ? (cc & (~E)) : (cc | E));
        pushMask((fast ? 129 : 255), false);
    }
    wait = Wait::running;
    cc |= ((vectorAddress == vectors::irq) ? I : (I | F));
    vector(vectorAddress);
}

void Cpu::software(int vectorAddress, bool entire) {
    prefetch();
    dead();
    if (entire) {
        cc |= E;
    }
    pushMask(255, false);
    if ((vectorAddress == vectors::swi)) {
        cc |= (F | I);
    }
    vector(vectorAddress);
}

int Cpu::step() {
    std::uint64_t before{};
    int firq{};
    int first{};
    int irq{};
    int op{};
    int page{};
    const unsigned char* table{};
    int vectorAddress{};
    if (pc == 0xA004 && wait == Wait::running && bus.disk) bus.serviceDisk(cc);
    before = bus.cycles;
    irq = (this->irq || bus.irq());
    firq = (this->firq || bus.firq());
    vectorAddress = (pendingNmi ? vectors::nmi : ((firq && (!(cc & F))) ? vectors::firq : ((irq && (!(cc & I))) ? vectors::irq : 0)));
    if (vectorAddress) {
        interrupt(vectorAddress);
    } else {
        if ((wait != Wait::running)) {
            if (((wait == Wait::sync) && (irq || firq))) {
                wait = Wait::running;
            }
            bus.idle();
        } else {
            start = pc;
            first = fetch();
            page = (((first == 16) || (first == 17)) ? first : 0);
            op = (page ? fetch() : first);
            code = ((page << 8) | op);
            table = ((page == 0) ? baseCycles : ((page == 16) ? page10Cycles : page11Cycles));
            if (table[op]) {
                execute(page, op);
            } else {
                if ((strictIllegal == Illegal::hardware)) {
                    undocumented(page, op);
                } else {
                    invalid();
                }
            }
        }
    }
    return (bus.cycles - before);
}

int Cpu::invalid(int post) {
    if ((strictIllegal != Illegal::nop)) {
        throw std::runtime_error("Opcode 6809 non valido: " + std::to_string(code) + " a " + std::to_string(start) + ", postbyte " + std::to_string(post));
    }
    dead();
    return (-1);
}

void Cpu::execute(int page, int op) {
    int ea{};
    int mask{};
    int useU{};
    if ((op >= 128)) {
        if (((!page) && (op == 141))) {
            relativeCall(false);
        } else {
            operand(page, op);
        }
        return;
    }
    if (((op < 16) || (op >= 64))) {
        unary(op);
        return;
    }
    if (((op >= 32) && (op <= 47))) {
        branch(op, (page != 0));
        return;
    }
    if (((op >= 48) && (op <= 51))) {
        ea = indexed();
        if ((ea < 0)) {
            return;
        }
        if ((op <= 49)) {
            cc = ((cc & (~Z)) | ((ea == 0) ? Z : 0));
            if ((op == 48)) {
                x = ea;
            } else {
                y = ea;
            }
        } else {
            if ((op == 50)) {
                s = ea;
                armed = true;
            } else {
                u = ea;
            }
        }
        dead();
        return;
    }
    if (((op >= 52) && (op <= 55))) {
        mask = fetch();
        useU = (!(!(op & 2)));
        dead(2);
        if ((op & 1)) {
            pullMask(mask, useU);
        } else {
            bus.read((useU ? u : s));
            pushMask(mask, useU);
        }
        return;
    }
    switch (op) {
    case 18: {
        prefetch();
        break;
    }
    case 19: {
        prefetch();
        dead(2);
        wait = Wait::sync;
        break;
    }
    case 22: {
        branch(32, true);
        break;
    }
    case 23: {
        relativeCall(true);
        break;
    }
    case 25: {
        daa();
        prefetch();
        break;
    }
    case 26: {
        cc |= fetch();
        prefetch();
        break;
    }
    case 28: {
        cc &= fetch();
        prefetch();
        break;
    }
    case 29: {
        setD(signed8(b));
        cc = ((cc & (~(N | Z))) | nz16(d()));
        prefetch();
        break;
    }
    case 30:
    case 31: {
        transfer((op == 30));
        break;
    }
    case 57: {
        prefetch();
        pullMask(128, false);
        break;
    }
    case 58: {
        x = ((x + b) & 65535);
        prefetch();
        dead();
        break;
    }
    case 59: {
        prefetch();
        cc = pull(false);
        pullMask(((cc & E) ? 254 : 128), false);
        break;
    }
    case 60: {
        cc = ((cc & fetch()) | E);
        prefetch();
        dead();
        pushMask(255, false);
        wait = Wait::cwai;
        break;
    }
    case 61: {
        setD((a * b));
        cc = (((cc & (~(Z | C))) | ((d() == 0) ? Z : 0)) | ((b & 128) ? C : 0));
        prefetch();
        dead(9);
        break;
    }
    case 63: {
        software(((!page) ? vectors::swi : ((page == 16) ? vectors::swi2 : vectors::swi3)), true);
        break;
    }
    default: {
        invalid();
        break;
    }
    }
}

void Cpu::branch(int op, bool wide) {
    int delta{};
    int different{};
    int take{};
    delta = (wide ? word() : signed8(fetch()));
    different = ((!(!(cc & N))) != (!(!(cc & V))));
    switch (((op >> 1) & 7)) {
    case 0: {
        take = true;
        break;
    }
    case 1: {
        take = (!(cc & (C | Z)));
        break;
    }
    case 2: {
        take = (!(cc & C));
        break;
    }
    case 3: {
        take = (!(cc & Z));
        break;
    }
    case 4: {
        take = (!(cc & V));
        break;
    }
    case 5: {
        take = (!(cc & N));
        break;
    }
    case 6: {
        take = (!different);
        break;
    }
    default: {
        take = ((!different) && (!(cc & Z)));
        break;
    }
    }
    dead();
    if ((take != (!(!(op & 1))))) {
        pc = ((pc + delta) & 65535);
        if (wide) {
            dead();
        }
    }
}

void Cpu::relativeCall(bool wide) {
    int offset{};
    offset = (wide ? word() : signed8(fetch()));
    dead((wide ? 4 : 3));
    pushWord(pc, false);
    pc = ((pc + offset) & 65535);
}

void Cpu::push(int byte, bool useU) {
    if (useU) {
        u = ((u - 1) & 65535);
    } else {
        s = ((s - 1) & 65535);
    }
    bus.write((useU ? u : s), (byte & 255));
}

void Cpu::pushWord(int value, bool useU) {
    push(value, useU);
    push((value >> 8), useU);
}

int Cpu::pull(bool useU) {
    int v{};
    v = bus.read((useU ? u : s));
    if (useU) {
        u = ((u + 1) & 65535);
    } else {
        s = ((s + 1) & 65535);
    }
    return v;
}

int Cpu::pullWord(bool useU) {
    const int high = pull(useU);
    return (high << 8) | pull(useU);
}

void Cpu::pushMask(int mask, bool useU) {
    if ((mask & 128)) {
        pushWord(pc, useU);
    }
    if ((mask & 64)) {
        pushWord((useU ? s : u), useU);
    }
    if ((mask & 32)) {
        pushWord(y, useU);
    }
    if ((mask & 16)) {
        pushWord(x, useU);
    }
    if ((mask & 8)) {
        push(dp, useU);
    }
    if ((mask & 4)) {
        push(b, useU);
    }
    if ((mask & 2)) {
        push(a, useU);
    }
    if ((mask & 1)) {
        push(cc, useU);
    }
}

void Cpu::pullMask(int mask, bool useU) {
    if ((mask & 1)) {
        cc = pull(useU);
    }
    if ((mask & 2)) {
        a = pull(useU);
    }
    if ((mask & 4)) {
        b = pull(useU);
    }
    if ((mask & 8)) {
        dp = pull(useU);
    }
    if ((mask & 16)) {
        x = pullWord(useU);
    }
    if ((mask & 32)) {
        y = pullWord(useU);
    }
    if ((mask & 64)) {
        if (useU) {
            s = pullWord(true);
        } else {
            u = pullWord(false);
        }
    }
    if ((mask & 128)) {
        pc = pullWord(useU);
    }
    bus.read((useU ? u : s));
}

int Cpu::getReg(int id) {
    switch (id) {
    case 0: {
        return d();
        break;
    }
    case 1: {
        return x;
        break;
    }
    case 2: {
        return y;
        break;
    }
    case 3: {
        return u;
        break;
    }
    case 4: {
        return s;
        break;
    }
    case 5: {
        return pc;
        break;
    }
    case 8: {
        return (65280 | a);
        break;
    }
    case 9: {
        return (65280 | b);
        break;
    }
    case 10: {
        return (65280 | cc);
        break;
    }
    case 11: {
        return (65280 | dp);
        break;
    }
    default: {
        return 65535;
        break;
    }
    }
}

void Cpu::setReg(int id, int value) {
    value &= 65535;
    switch (id) {
    case 0: {
        setD(value);
        break;
    }
    case 1: {
        x = value;
        break;
    }
    case 2: {
        y = value;
        break;
    }
    case 3: {
        u = value;
        break;
    }
    case 4: {
        s = value;
        break;
    }
    case 5: {
        pc = value;
        break;
    }
    case 8: {
        a = (value & 255);
        break;
    }
    case 9: {
        b = (value & 255);
        break;
    }
    case 10: {
        cc = (value & 255);
        break;
    }
    case 11: {
        dp = (value & 255);
        break;
    }
    }
}

void Cpu::transfer(bool exchange) {
    int a{};
    int b{};
    int dst{};
    int post{};
    int src{};
    post = fetch();
    src = (post >> 4);
    dst = (post & 15);
    if (((strictIllegal != Illegal::hardware) && ((((((src ^ dst) & 8) || (src > 11)) || (dst > 11)) || ((src & 6) == 6)) || ((dst & 6) == 6)))) {
        invalid(post);
        return;
    }
    a = getReg(src);
    b = getReg(dst);
    setReg(dst, a);
    if (exchange) {
        setReg(src, b);
    } else {
        if ((dst == 4)) {
            armed = true;
        }
    }
    dead((exchange ? 6 : 4));
}

int Cpu::indexed() {
    int address{};
    int amount{};
    int base{};
    int id{};
    int mode{};
    int offset{};
    int p{};
    p = fetch();
    id = (1 + ((p >> 5) & 3));
    base = getReg(id);
    if ((p < 128)) {
        offset = ((p & 31) - ((p & 16) << 1));
        prefetch();
        dead();
        return ((base + offset) & 65535);
    }
    mode = (p & 15);
    address = base;
    switch (mode) {
    case 0:
    case 1:
    case 2:
    case 3: {
        amount = (1 + (mode & 1));
        if ((mode & 2)) {
            address -= amount;
        }
        setReg(id, ((mode & 2) ? address : (base + amount)));
        prefetch();
        dead((1 + amount));
        break;
    }
    case 4: {
        prefetch();
        break;
    }
    case 5:
    case 6: {
        address += signed8(((mode == 5) ? b : a));
        prefetch();
        dead();
        break;
    }
    case 8: {
        address += signed8(fetch());
        prefetch();
        break;
    }
    case 9: {
        address += word();
        dead(3);
        break;
    }
    case 11: {
        address += d();
        prefetch();
        bus.read(((pc + 1) & 65535));
        dead(3);
        break;
    }
    case 12:
    case 13: {
        offset = ((mode == 12) ? signed8(fetch()) : word());
        address = (pc + offset);
        dead(((mode == 12) ? 1 : 4));
        break;
    }
    case 15: {
        address = word();
        dead();
        break;
    }
    default: {
        address = 0;
        break;
    }
    }
    address &= 65535;
    if ((p & 16)) {
        address = read16(address);
        dead();
    }
    return address;
}

int Cpu::address(int mode) {
    int ea{};
    if ((mode == 2)) {
        return indexed();
    }
    ea = ((mode == 1) ? ((dp << 8) | fetch()) : word());
    dead();
    return ea;
}

void Cpu::daa() {
    int corrected{};
    int high{};
    int low{};
    low = (((a & 15) > 9) || (cc & H));
    high = ((a > 153) || (cc & C));
    corrected = ((a + (low ? 6 : 0)) + (high ? 96 : 0));
    a = (corrected & 255);
    cc = (((cc & (~NZV)) | nz8(a)) | ((corrected > 255) ? C : 0));
}

int Cpu::arithmetic8(int left, int right, int borrow, bool sub) {
    int half{};
    int overflow{};
    int result{};
    int sum{};
    sum = (sub ? ((left - right) - borrow) : ((left + right) + borrow));
    result = (sum & 255);
    overflow = (((sub ? (left ^ right) : (~(left ^ right))) & (left ^ result)) & 128);
    half = (((!sub) && (((left ^ right) ^ result) & 16)) ? H : 0);
    cc = (((((cc & (~(sub ? NZVC : (NZVC | H)))) | nz8(result)) | ((sum & 256) ? C : 0)) | (overflow ? V : 0)) | half);
    return result;
}

int Cpu::arithmetic16(int left, int right, bool sub) {
    int overflow{};
    int sum{};
    sum = (sub ? (left - right) : (left + right));
    overflow = (((sub ? (left ^ right) : (~(left ^ right))) & (left ^ sum)) & 32768);
    cc = ((((cc & (~NZVC)) | nz16(sum)) | ((sum & 65536) ? C : 0)) | (overflow ? V : 0));
    prefetch();
    return (sum & 65535);
}

void Cpu::operand(int page, int op) {
    int acc{};
    int byte{};
    int data{};
    int ea{};
    int groupB{};
    int id{};
    int low{};
    int mode{};
    int reg{};
    int result{};
    mode = ((op >> 4) & 3);
    low = (op & 15);
    groupB = (!(!(op & 64)));
    ea = (mode ? address(mode) : 0);
    if ((ea < 0)) {
        return;
    }
    if (((low == 13) && (!groupB))) {
        prefetch();
        dead();
        pushWord(pc, false);
        pc = ea;
        return;
    }
    if (((low == 3) || (low >= 12))) {
        if (((low == 3) || ((low == 12) && (!groupB)))) {
            reg = ((low == 3) ? ((page == 17) ? u : d()) : ((page == 17) ? s : ((page == 16) ? y : x)));
            data = (mode ? read16(ea) : word());
            result = arithmetic16(reg, data, (!groupB));
            if (((!page) && (low == 3))) {
                setD(result);
            }
        } else {
            id = ((low < 14) ? 0 : ((groupB ? 3 : 1) + ((page == 16) ? 1 : 0)));
            if ((low & 1)) {
                data = getReg(id);
                write16(ea, data);
            } else {
                data = (mode ? read16(ea) : word());
                setReg(id, data);
                if ((id == 4)) {
                    armed = true;
                }
            }
            cc = ((cc & (~NZV)) | nz16(data));
        }
        return;
    }
    acc = (groupB ? b : a);
    if ((low == 7)) {
        cc = ((cc & (~NZV)) | nz8(acc));
        bus.write(ea, acc);
        return;
    }
    byte = (mode ? bus.read(ea) : fetch());
    if ((((low <= 2) || (low == 9)) || (low == 11))) {
        result = arithmetic8(acc, byte, (((low == 2) || (low == 9)) ? (cc & C) : 0), (low <= 2));
        if ((low == 1)) {
            return;
        }
    } else {
        result = ((low == 6) ? byte : ((low == 8) ? (acc ^ byte) : ((low == 10) ? (acc | byte) : (acc & byte))));
        cc = ((cc & (~NZV)) | nz8(result));
        if ((low == 5)) {
            return;
        }
    }
    if (groupB) {
        b = result;
    } else {
        a = result;
    }
}

void Cpu::unary(int op) {
    int ea{};
    int form{};
    int kind{};
    int preserve{};
    int inRegister{};
    int result{};
    int value{};
    form = (op >> 4);
    inRegister = ((form == 4) || (form == 5));
    ea = (inRegister ? 0 : address(((form == 0) ? 1 : (form - 4))));
    if ((ea < 0)) {
        return;
    }
    kind = (op & 15);
    if (((kind == 14) && (!inRegister))) {
        pc = ea;
        return;
    }
    value = (inRegister ? ((form == 4) ? a : b) : bus.read(ea));
    if ((kind == 2)) {
        kind = ((cc & C) ? 3 : 0);
    }
    result = value;
    preserve = (cc & (~NZVC));
    switch (kind) {
    case 0:
    case 1: {
        result = ((-value) & 255);
        preserve |= ((value ? C : 0) | ((value == 128) ? V : 0));
        break;
    }
    case 3: {
        result = (value ^ 255);
        preserve |= C;
        break;
    }
    case 4:
    case 5:
    case 6:
    case 7: {
        result = ((value >> 1) | ((kind == 6) ? ((cc & C) << 7) : ((kind == 7) ? (value & 128) : 0)));
        preserve |= ((cc & V) | (value & C));
        break;
    }
    case 8:
    case 9: {
        result = (((value << 1) & 255) | ((kind == 9) ? (cc & C) : 0));
        preserve |= ((value >> 7) | (((value ^ result) & 128) ? V : 0));
        break;
    }
    case 10:
    case 11: {
        result = ((value - 1) & 255);
        preserve |= (((kind == 11) ? static_cast<int>((value != 0)) : (cc & C)) | ((value == 128) ? V : 0));
        break;
    }
    case 12: {
        result = ((value + 1) & 255);
        preserve |= ((cc & C) | ((value == 127) ? V : 0));
        break;
    }
    case 13: {
        cc = ((cc & (~NZV)) | nz8(value));
        dead((inRegister ? 1 : 2));
        return;
        break;
    }
    case 14:
    case 15: {
        result = 0;
        if ((kind == 14)) {
            preserve |= (cc & C);
        }
        break;
    }
    }
    cc = (preserve | nz8(result));
    prefetch();
    if ((!inRegister)) {
        bus.write(ea, result);
    } else {
        if ((form == 4)) {
            a = result;
        } else {
            b = result;
        }
    }
}

void Cpu::undocumented(int page, int op) {
    int id{};
    int v{};
    int word{};
    if (((!page) && ((op < 16) || ((op >= 64) && (op <= 127))))) {
        unary(op);
    } else {
        if ((op == 62)) {
            software(((!page) ? vectors::reset : ((page == 16) ? vectors::swi2 : vectors::firq)), false);
        } else {
            if (((page == 16) && (op == 32))) {
                branch(op, true);
            } else {
                if (((!page) && (op == 24))) {
                    v = bus.read(pc);
                    cc = ((((cc & v) << 1) | ((cc & Z) >> 1)) & 255);
                } else {
                    if (((!page) && (op == 27))) {
                        prefetch();
                    } else {
                        if (((!page) && (op == 56))) {
                            bus.idle();
                            cc &= fetch();
                            prefetch();
                        } else {
                            if (((op == 135) || (op == 199))) {
                                fetch();
                                cc = ((cc & (~NZV)) | nz8(((op == 135) ? a : b)));
                            } else {
                                if (((op == 143) || (op == 207))) {
                                    id = (((op == 143) ? 1 : 3) + ((page == 16) ? 1 : 0));
                                    word = getReg(id);
                                    fetch();
                                    bus.write(pc, (word & 255));
                                    pc = ((pc + 1) & 65535);
                                    cc = ((cc & (~NZV)) | nz16(word));
                                } else {
                                    if ((page && ((op & 207) == 195))) {
                                        operand(page, op);
                                    } else {
                                        invalid();
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
}

#pragma once
#include "bus.hpp"

namespace flo {
struct Cpu {
    enum class Wait { running, sync, cwai };
    enum class Illegal { hardware, nop, error };
    explicit Cpu(Bus& bus) : bus(bus) { reset(); }
    Bus& bus;
    int a{}, b{}, x{}, y{}, s{}, u{}, pc{}, dp{}, cc{}, start{}, code{};
    bool irq{}, firq{}, armed{}, nmiLine{}, pendingNmi{};
    Wait wait{Wait::running};
    Illegal strictIllegal{Illegal::hardware};
    int d() const { return (a << 8) | b; }
    void setD(int value) { a = (value >> 8) & 255; b = value & 255; }
    void setNmi(bool asserted);
    void powerOn() { irq = firq = false; start = code = 0; strictIllegal = Illegal::hardware; reset(); }
    int reset();
    int fetch();
    int word();
    int read16(int a);
    void write16(int a, int value);
    void dead(int count = 1);
    void prefetch();
    void vector(int a);
    void interrupt(int vectorAddress);
    void software(int vectorAddress, bool entire);
    int step();
    int invalid(int post = -1);
    void execute(int page, int op);
    void branch(int op, bool wide);
    void relativeCall(bool wide);
    void push(int byte, bool useU);
    void pushWord(int value, bool useU);
    int pull(bool useU);
    int pullWord(bool useU);
    void pushMask(int mask, bool useU);
    void pullMask(int mask, bool useU);
    int getReg(int id);
    void setReg(int id, int value);
    void transfer(bool exchange);
    int indexed();
    int address(int mode);
    void daa();
    int arithmetic8(int left, int right, int borrow, bool sub);
    int arithmetic16(int left, int right, bool sub);
    void operand(int page, int op);
    void unary(int op);
    void undocumented(int page, int op);
};
}

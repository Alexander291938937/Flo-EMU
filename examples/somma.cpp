#include "machine.hpp"
#include <iostream>

int main() {
    flo::Machine emu;
    // LDA #21; ADDA #21; STA $2100.
    emu.loadProgram({0x86, 21, 0x8B, 21, 0xB7, 0x21, 0x00}, 0x3000);
    for (int step=0; step<3; ++step) emu.cpu.step();
    const auto value=emu.bus.peek(0x2100);
    std::cout << value << '\n';
    return !(value==42 && emu.cpu.a==42 && emu.cpu.pc==0x3007);
}

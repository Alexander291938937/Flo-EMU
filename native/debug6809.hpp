#pragma once
#include "machine.hpp"
#include <cstddef>
#include <string>

namespace flo {
struct Disassembly {
    int length;
    std::wstring text;
};
Disassembly disassemble(Bus&, int address);
bool runToAddress(Machine&, int address, std::size_t limit = 100000);
bool testDebuggerCore();
}

#pragma once
#include "machine.hpp"
namespace flo {
Bytes diagnosticRom();
Bytes sampleTape();
Bytes blankDisk();
void selectDemoMode(Machine& machine,int mode);
}

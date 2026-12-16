#pragma once
#include "machine.hpp"
#include <windows.h>

namespace flo {
// Blocks in a modal message loop; the caller owns the emulator pause policy.
void openDebugger(HWND owner,Machine& machine);
// Exercises the real hidden Windows controls on an independent test machine.
bool smokeTestDebugger(HWND owner);
}

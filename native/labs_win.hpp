#pragma once
#include "machine.hpp"
#include <windows.h>
namespace flo {
void openLabs(HWND owner,Machine& machine);
void openVirtualKeyboard(HWND owner,Machine& machine);
void closeTools(HWND owner) noexcept;
void mergeVirtualJoystick(HWND owner,int& directions,int& buttons) noexcept;
bool smokeTestLabs(HWND owner);
}

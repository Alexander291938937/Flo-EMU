#pragma once
#include <windows.h>
#include "machine.hpp"
#include <string>

namespace flo {
std::wstring clipboardText(HWND owner);
std::filesystem::path localStatePath(const Bytes& encodedState);
}

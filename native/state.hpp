#pragma once
#include "machine.hpp"
#include <string_view>

namespace flo {
// 1024 bytes of machine fields, 128 KiB of RAM, two 704x220 RGBA previews.
inline constexpr std::size_t stateBodySize = 1024 + 131072 + 704 * 220 * 8;
inline constexpr std::size_t stateMaxSize = stateBodySize + 1001000;
Bytes encodeState(const Machine& machine, std::string_view password = {});
void decodeState(Machine& machine, const Bytes& state, std::string_view password = {});
}

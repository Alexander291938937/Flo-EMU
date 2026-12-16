#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace flo {
// The hardware samples use positive X=right and positive Y=up.
struct PadInput {
    bool connected{};
    int x{}, y{};
    int hatX{}, hatY{};
    std::uint32_t buttons{};
};

struct PadBinding {
    bool enabled{};
    int controller{};
    int deadZone{25};
    int fire{0}, second{1};
};

using PadBindings = std::array<PadBinding, 2>;
using PadInputs = std::array<PadInput, 4>;

constexpr bool padButton(std::uint32_t buttons, int index) noexcept {
    return index >= 0 && index < 32 && (buttons & (std::uint32_t{1} << index));
}

// Merge both ports into fresh keyboard-derived active-low bytes. Each sample
// is a complete snapshot, so releasing or unplugging a pad releases its bits.
inline void mergePads(const PadBindings& bindings, const PadInputs& inputs,
                      int& directions, int& buttons) noexcept {
    for (unsigned port=0; port<bindings.size(); ++port) {
        const auto& b=bindings[port];
        if (!b.enabled || b.controller<0 || b.controller>=static_cast<int>(inputs.size())) continue;
        const auto& p=inputs[b.controller];
        if (!p.connected) continue;
        const int threshold=std::clamp(b.deadZone,0,95)*32768/100;
        const int pressed=((p.y>threshold || p.hatY>0)?1:0) |
                          ((p.y< -threshold || p.hatY<0)?2:0) |
                          ((p.x< -threshold || p.hatX<0)?4:0) |
                          ((p.x>threshold || p.hatX>0)?8:0);
        const int fire=(padButton(p.buttons,b.fire)?64:0) | (padButton(p.buttons,b.second)?4:0);
        directions &= ~(pressed << (4*port));
        buttons &= ~(fire << port);
    }
}

class PhysicalGamepads {
public:
    PhysicalGamepads();
    ~PhysicalGamepads();
    PhysicalGamepads(const PhysicalGamepads&)=delete;
    PhysicalGamepads& operator=(const PhysicalGamepads&)=delete;
    void apply(const PadBindings& bindings,int& directions,int& buttons) noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}

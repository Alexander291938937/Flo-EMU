#pragma once
#include "bus.hpp"
namespace flo {
struct CrtOptions { int lines{60}, curve{10}, glow{20}, mask{10}; };
class CrtDisplay {
    CrtOptions options_{-1,-1,-1,-1};
    std::vector<int> source;
    std::vector<std::uint32_t> shaded;
    std::array<unsigned, 12> gains{};
public:
    const std::vector<std::uint32_t>& draw(const std::vector<std::uint32_t>& rgb,
                                           const CrtOptions& options);
private:
    std::vector<std::uint32_t> result;
};
Bytes encodePng(const std::vector<std::uint32_t>& rgb, unsigned width, unsigned height);
bool testDisplay();
}

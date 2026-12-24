#pragma once
#include "bus.hpp"
namespace flo {
// The border is outside the 640x200 core raster. An eight-pixel margin in
// 320x200 logical coordinates corresponds to 16 columns of the core raster.
constexpr int screenWidth=640, screenRows=200;
constexpr int borderColumns=16, borderRows=8;
constexpr int borderedWidth=screenWidth+2*borderColumns;
constexpr int borderedRows=screenRows+2*borderRows;
// Host rendering only. The original linear mapping is retained by default
// for core/API callers and save previews; the Win32 UI selects EF9369.
enum class PaletteProfile { linear, ef9369 };
std::uint32_t paletteRgb(const Bus& bus,unsigned index,PaletteProfile profile=PaletteProfile::linear);
void composeBorder(const std::vector<std::uint32_t>& active,const Bus& bus,
                   std::vector<std::uint32_t>& result,PaletteProfile profile=PaletteProfile::linear);
struct ScreenFit { int width,height; };
ScreenFit fitScreen(int clientWidth,int clientHeight,int width,int rows);
struct CrtOptions { int lines{60}, curve{10}, glow{20}, mask{10}; };
class CrtDisplay {
    CrtOptions options_{-1,-1,-1,-1};
    std::vector<int> source;
    int sourceWidth{}, sourceRows{};
    std::vector<std::uint32_t> shaded;
    std::array<unsigned, 12> gains{};
public:
    const std::vector<std::uint32_t>& draw(const std::vector<std::uint32_t>& rgb,
                                           const CrtOptions& options,int width=screenWidth,int rows=screenRows);
private:
    std::vector<std::uint32_t> result;
};
Bytes encodePng(const std::vector<std::uint32_t>& rgb, unsigned width, unsigned height);
bool testDisplay();
}

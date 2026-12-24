#include "display.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace flo {
std::uint32_t paletteRgb(const Bus& bus,unsigned index,PaletteProfile profile) {
    // Thomson EF9369 data sheet p.7, normalized analog transfer function
    // round(255 * pow(N / 15, 1 / 2.8)). No emulated registers are changed.
    static constexpr unsigned levels[16]={0,97,124,144,159,172,184,194,204,212,221,228,235,242,249,255};
    const auto channel=[&](unsigned n) { return profile==PaletteProfile::ef9369?levels[n]:n*17u; };
    const auto lo=bus.palette[2*(index&15)], hi=bus.palette[2*(index&15)+1];
    return (channel(lo&15)<<16)|(channel(lo>>4)<<8)|channel(hi&15);
}
void composeBorder(const std::vector<std::uint32_t>& active,const Bus& bus,
                   std::vector<std::uint32_t>& result,PaletteProfile profile) {
    if (active.size()!=screenWidth*screenRows)
        throw std::invalid_argument("Fotogramma non valido");
    // SYSTEM2 ($A7DD), low nibble; upper bits select video/ROM banks.
    result.assign(borderedWidth*borderedRows,paletteRgb(bus,bus.sys2&15,profile));
    for (int y=0;y<screenRows;++y)
        std::copy_n(active.begin()+y*screenWidth,screenWidth,
                    result.begin()+(y+borderRows)*borderedWidth+borderColumns);
}
ScreenFit fitScreen(int clientWidth,int clientHeight,int width,int rows) {
    if (clientWidth<=0 || clientHeight<=0 || width<=0 || rows<=0) return {0,0};
    const int height=rows*2;
    return {std::max(1,std::min(clientWidth,int(std::int64_t(clientHeight)*width/height))),
            std::max(1,std::min(clientHeight,int(std::int64_t(clientWidth)*height/width)))};
}
const std::vector<std::uint32_t>& CrtDisplay::draw(const std::vector<std::uint32_t>& rgb,const CrtOptions& options,int width,int rows) {
    const int height=rows*2;
    if (!((width==screenWidth && rows==screenRows) ||
          (width==borderedWidth && rows==borderedRows)) ||
          rgb.size()!=std::size_t(width)*rows) throw std::invalid_argument("Fotogramma non valido");
    if (source.empty() || options_.curve!=options.curve || sourceWidth!=width || sourceRows!=rows) {
        sourceWidth=width; sourceRows=rows;
        source.resize(width*height);
        const double curve=std::clamp(options.curve,0,40)/100.;
        for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
            const double cx=width/2.,cy=height/2.;
            const double dx=(x-cx)/cx,dy=(y-cy)/cy;
            const int sx=static_cast<int>(std::floor(x+cx*curve*dx*dy*dy));
            const int sy=static_cast<int>(std::floor(y+cy*curve*dy*dx*dx));
            source[y*width+x]=sx>=0&&sx<width&&sy>=0&&sy<height?sy*width+sx:-1;
        }
    }
    const int mask=std::clamp(options.mask,0,100),lines=std::clamp(options.lines,0,200);
    if (options_.mask!=options.mask || options_.lines!=options.lines) {
        gains={};
        for (unsigned y=0;y<2;++y) for (unsigned same=0;same<2;++same)
            gains[y*2+same]=(255-y*lines)*(same?100:100-mask);
    }
    const unsigned glow=std::clamp(options.glow,0,100);
    options_=options;
    shaded.resize(width*height); result.resize(width*height);
    for (int y=0;y<height;++y) {
        const int row=y/2*width, upper=std::max(0,y/2-1)*width, lower=std::min(rows-1,y/2+1)*width;
        for (int x=0;x<width;++x) {
            const auto v=rgb[row+x];
            const auto l=rgb[row+std::max(0,x-1)],r=rgb[row+std::min(width-1,x+1)];
            const auto u=rgb[upper+x],d=rgb[lower+x];
            std::uint32_t out=0;
            for (int c=0;c<3;++c) {
                const unsigned shift=16-8*c;
                const unsigned px=(v>>shift)&255;
                const unsigned blur=(((l>>shift)&255)+((r>>shift)&255)+
                                     ((u>>shift)&255)+((d>>shift)&255)+4*px)/8;
                const unsigned lit=px+((255-px)*blur*glow+12750)/25500;
                out|=(lit*gains[(y&1)*2+(x%3==c)]+12750)/25500<<shift;
            }
            shaded[y*width+x]=out;
        }
    }
    for (int i=0;i<width*height;++i) result[i]=source[i]<0?0:shaded[source[i]];
    return result;
}
namespace {
void big32(Bytes& dst,std::uint32_t n) {
    for (int bit=24;bit>=0;bit-=8) dst.push_back(static_cast<std::uint8_t>(n>>bit));
}
std::uint32_t crc32(const std::uint8_t* src,std::size_t length) {
    std::uint32_t crc=0xffffffff;
    for (std::size_t i=0;i<length;++i) {
        crc^=src[i];
        for (int bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return crc^0xffffffff;
}
void chunk(Bytes& output,const char* name,const Bytes& payload) {
    big32(output,static_cast<std::uint32_t>(payload.size()));
    const auto offset=output.size();
    output.insert(output.end(),name,name+4);
    output.insert(output.end(),payload.begin(),payload.end());
    big32(output,crc32(output.data()+offset,output.size()-offset));
}
}
Bytes encodePng(const std::vector<std::uint32_t>& rgb,unsigned w,unsigned h) {
    if (!w || !h || w>1280 || h>800 || rgb.size()!=w*h)
        throw std::invalid_argument("Dimensioni PNG non valide");
    Bytes raw;
    raw.reserve((w*3+1)*h);
    std::uint32_t a=1,b=0;
    auto put=[&](std::uint8_t v){raw.push_back(v);a=(a+v)%65521;b=(b+a)%65521;};
    for (unsigned y=0;y<h;++y) {
        put(0);
        for (unsigned x=0;x<w;++x) {
            const auto v=rgb[y*w+x];
            for (int shift:{16,8,0}) put(static_cast<std::uint8_t>(v>>shift));
        }
    }
    Bytes data{0x78,0x01};
    for (std::size_t offset=0;offset<raw.size();) {
        const auto size=std::min<std::size_t>(65535,raw.size()-offset);
        const std::uint16_t complement=static_cast<std::uint16_t>(~size);
        data.push_back(offset+size==raw.size()?1:0);
        for (const auto v:{static_cast<std::uint8_t>(size),static_cast<std::uint8_t>(size>>8),
                           static_cast<std::uint8_t>(complement),static_cast<std::uint8_t>(complement>>8)})
            data.push_back(v);
        data.insert(data.end(),raw.begin()+offset,raw.begin()+offset+size);
        offset+=size;
    }
    big32(data,b<<16|a);
    Bytes png{137,80,78,71,13,10,26,10},header;
    big32(header,w);big32(header,h);
    header.insert(header.end(),{8,2,0,0,0});
    chunk(png,"IHDR",header);chunk(png,"IDAT",data);chunk(png,"IEND",{});
    return png;
}
bool testDisplay() {
    CrtDisplay crt;
    std::vector<std::uint32_t> input(640*200,0x00ffffff);
    const auto& plain=crt.draw(input,{0,0,0,0});
    if (plain.size()!=640*400 || plain.front()!=input.front() || plain.back()!=input.back()) return false;
    const auto& textured=crt.draw(input,{60,10,20,10});
    if (textured.front()!=0 || textured[200*640+320]==0 ||
        textured[200*640+320]==textured[201*640+320]) return false;
    Bus bus;
    // Independently derive the reference from the datasheet equation and
    // exercise all 4096 RGB values through the actual palette I/O ports.
    const auto reference=[](unsigned n) {return unsigned(std::lround(255*std::pow(n/15.,1./2.8)));};
    for(unsigned r=0;r<16;++r) for(unsigned g=0;g<16;++g) for(unsigned b=0;b<16;++b) {
        const unsigned index=(r+g+b)&15;
        bus.write(0xA7DB,index*2);
        bus.write(0xA7DA,(g<<4)|r);
        bus.write(0xA7DA,0xF0|b);
        const auto hardware=(reference(r)<<16)|(reference(g)<<8)|reference(b);
        const auto linear=(r*17u<<16)|(g*17u<<8)|(b*17u);
        if(paletteRgb(bus,index,PaletteProfile::ef9369)!=hardware ||
           paletteRgb(bus,index,PaletteProfile::linear)!=linear) return false;
    }
    std::vector<std::uint32_t> bordered;
    for (int i=0;i<16;++i) {
        bus.write(0xA7DB,i*2);
        bus.write(0xA7DA,(15-i)*16+i);
        bus.write(0xA7DA,0xF0|i);
        // All upper-nibble combinations must leave the border index unchanged.
        for(int bank=0;bank<16;++bank) {
            bus.write(0xA7DD,bank*16+i);
            for(auto profile:{PaletteProfile::linear,PaletteProfile::ef9369}) {
            composeBorder(input,bus,bordered,profile);
            const auto channel=[&](unsigned v) {return profile==PaletteProfile::linear?v*17u:reference(v);};
            const auto color=(channel(i)<<16)|(channel(15-i)<<8)|channel(i);
            if (bordered.size()!=borderedWidth*borderedRows || bordered.front()!=color ||
                bordered.back()!=color) return false;
            for (int y=0;y<borderedRows;++y) for (int x=0;x<borderedWidth;++x) {
                const bool active=y>=borderRows && y<borderRows+screenRows &&
                                  x>=borderColumns && x<borderColumns+screenWidth;
                if (bordered[y*borderedWidth+x]!=(active?input[0]:color)) return false;
            }
            }
        }
    }
    // Cover nonuniform content, palette change without a register write,
    // CRT cache resizing, then return to the original geometry.
    for (std::size_t i=0;i<input.size();++i) input[i]=std::uint32_t(i);
    bus.write(0xA7DB,31); bus.write(0xA7DA,0x0B);
    composeBorder(input,bus,bordered);
    if (bordered.front()!=0xff00bb) return false;
    composeBorder(input,bus,bordered,PaletteProfile::ef9369);
    if(bordered.front()!=(0xff0000u|reference(11))) return false;
    for (int y=0;y<screenRows;++y) for(int x=0;x<screenWidth;++x)
        if (bordered[(y+borderRows)*borderedWidth+x+borderColumns]!=input[y*screenWidth+x])
            return false;
    const auto& withCrt=crt.draw(bordered,{0,0,0,0},borderedWidth,borderedRows);
    if (withCrt.size()!=borderedWidth*borderedRows*2) return false;
    for(int y=0;y<borderedRows*2;++y) for(int x=0;x<borderedWidth;++x)
        if (withCrt[y*borderedWidth+x]!=bordered[(y/2)*borderedWidth+x]) return false;
    const auto borderPng=encodePng(withCrt,borderedWidth,borderedRows*2);
    if (borderPng.size()<24 || borderPng[18]!=2 || borderPng[19]!=160 ||
        borderPng[22]!=1 || borderPng[23]!=176) return false;
    const auto& withoutCrt=crt.draw(input,{0,0,0,0});
    for(int y=0;y<screenRows*2;++y) for(int x=0;x<screenWidth;++x)
        if (withoutCrt[y*screenWidth+x]!=input[(y/2)*screenWidth+x]) return false;
    const auto wide=fitScreen(1200,432,borderedWidth,borderedRows);
    const auto tall=fitScreen(672,1000,borderedWidth,borderedRows);
    const auto oldAspect=fitScreen(640,800,screenWidth,screenRows);
    if (wide.width!=672 || wide.height!=432 || tall.width!=672 || tall.height!=432 ||
        oldAspect.width!=640 || oldAspect.height!=400) return false;
    const auto png=encodePng({0x00ff0000,0x0000ff00,0x000000ff,0x00ffffff},2,2);
    return png.size()>50&&png[0]==137&&png[1]==80;
}
}

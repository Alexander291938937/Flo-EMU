#include "display.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace flo {
const std::vector<std::uint32_t>& CrtDisplay::draw(const std::vector<std::uint32_t>& rgb,const CrtOptions& options) {
    constexpr int width=640,height=400;
    if (rgb.size()!=128000) throw std::invalid_argument("Fotogramma non valido");
    if (source.empty() || options_.curve!=options.curve) {
        source.resize(width*height);
        const double curve=std::clamp(options.curve,0,40)/100.;
        for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
            const double dx=(x-320.)/320.,dy=(y-200.)/200.;
            const int sx=static_cast<int>(std::floor(x+320*curve*dx*dy*dy));
            const int sy=static_cast<int>(std::floor(y+200*curve*dy*dx*dx));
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
        const int row=y/2*width, upper=std::max(0,y/2-1)*width, lower=std::min(199,y/2+1)*width;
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
    const auto png=encodePng({0x00ff0000,0x0000ff00,0x000000ff,0x00ffffff},2,2);
    return png.size()>50&&png[0]==137&&png[1]==80;
}
}

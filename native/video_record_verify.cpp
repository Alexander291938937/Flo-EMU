#include "video_record.hpp"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    const auto path=std::filesystem::path(argv[1]);
    const bool webm=path.extension()==".webm";
    constexpr int frames=100, width=640,height=200;
    flo::VideoRecorder recorder;
    recorder.start(path);
    std::vector<std::uint32_t> rgb(width*height);
    std::vector<std::int16_t> pcm(958);
    for(int f=0;f<frames;++f) {
        for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
            // Low-color repeating texture and one moving sprite, akin to a PC128 screen.
            const bool sprite=x>=f*5 && x<f*5+32 && y>=70 && y<102;
            const unsigned r=sprite?255:((x/16+y/8)%8)*32, g=(y/32)*32, b=((x/32+y/32)%4)*64;
            rgb[y*width+x]=(r<<16)|(g<<8)|b;
        }
        pcm.resize(f%2?958:959);
        for(std::size_t n=0;n<pcm.size();++n) pcm[n]=((f*959+int(n))%120-60)*120;
        if(recorder.submit(rgb,pcm)) {
            recorder.stop();
            throw std::runtime_error("Worker terminated prematurely.");
        }
        if(webm) std::this_thread::sleep_for(std::chrono::milliseconds(35));
    }
    recorder.stop();
    std::ifstream in(path,std::ios::binary);
    char magic[6]{};
    if(!in.read(magic,sizeof magic)) return 4;
    if(webm ? std::string(magic,4)!="\x1a\x45\xdf\xa3" : std::string(magic,6)!="GIF89a") return 3;
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }

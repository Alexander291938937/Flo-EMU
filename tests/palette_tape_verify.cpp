#include "win32.cpp"
#include <iostream>
#include <limits>
#include <chrono>
static void require(bool p,const char* why) { if(!p) throw std::runtime_error(why); }
int main(int argc,char** argv) try {
    require(argc==4,"usage: rapid_tape_verify <rom> <k7> <out>");
    App app;
    app.openRom({std::filesystem::u8path(argv[1])});
    require(!app.openTape(std::filesystem::u8path(argv[2]),true),"multistage must use normal tape boot");
    require(app.autoplayFrame==150 && !app.machine.bus.playing,"autoplay delay");
    auto& b=app.machine.bus; auto& m=app.machine;
    const auto wall=Clock::now();
    unsigned activeTicks=0, totalTicks=0, maxBatch=0;
    std::uint64_t totalFrames=0, acceleratedFrames=0;
    const auto tick=[&]() {
        const auto f=b.frames, pos=b.position;
        const auto n=app.runTick();
        require(b.frames-f==n,"frame count drift");
        require(n>=1&&n<=128,"batch limit");
        if(n>1){++activeTicks;acceleratedFrames+=n;}
        maxBatch=std::max(maxBatch,n); ++totalTicks; totalFrames+=n;
        require(b.position>=pos,"tape moved backwards");
        require(!b.audio.enabled && b.audio.pcm.empty(),"audio must remain disabled");
        return n;
    };
    const auto snap=[&](const std::string& name){
        app.renderCurrent();
        const auto& pixels=app.displayPixels();
        const auto png=flo::encodePng(app.crt.draw(pixels,{0,0,0,0},app.displayWidth(),app.displayRows()),app.displayWidth(),app.displayRows()*2);
        std::ofstream out(std::filesystem::u8path(argv[3])/name,std::ios::binary);
        out.write(reinterpret_cast<const char*>(png.data()),png.size());
    };
    // Exercise disabled toggle and normal paced frame before enabling.
    app.fastTapeOn=false; require(tick()==1,"toggle disabled");
    app.fastTapeOn=true;
    for(unsigned i=0;i<100000 && !(b.playing&&!b.tapeMotorOn() && b.peek(0x31e0)==0xa5);++i) {
        tick();
        if(b.frames>20000) throw std::runtime_error("first stage deadline");
    }
    require(b.playing && !b.tapeMotorOn() && b.peek(0x31e0)==0xa5,"title marker not reached");
    const auto first=b.frames, parked=b.position;
    std::wcout<<L"Stage1 frame="<<first<<L" pos="<<parked<<L" CRA="<<b.ports[0].control<<L" status="<<app.tapeTitle()<<L"\n";
    for(unsigned i=0;i<4000;++i) {
        require(tick()==1 && b.position==parked,"parked motor consumed tape or warped");
    }
    snap("rapid-title.png");
    // Match the controlled user input: hold Space / fire for 50 guest frames.
    const auto titleEnd=b.frames;
    app.keyboardButtons=191; b.keys[0]|=16;
    for(unsigned i=0;i<50;++i) app.runFrame();
    app.keyboardButtons=255; b.keys[0]&=~16;
    bool resumed=b.position>parked;
    const auto deadline=b.frames+22000;
    for(;b.frames<deadline;) {
        if(b.position>parked) resumed=true;
        if(resumed && b.peek(0x31e0)==0xa5 && !b.tapeMotorOn()) break;
        tick();
    }
    require(resumed && b.position>parked && b.peek(0x31e0)==0xa5 && !b.tapeMotorOn(),"stage2 marker missing");
    std::wcout<<L"Stage2 frame="<<b.frames<<L" delta="<<b.frames-titleEnd<<L" pos="<<b.position<<L" CRA="<<b.ports[0].control<<L" status="<<app.tapeTitle()<<L"\n";
    for(unsigned i=0;i<1500;++i) tick();
    snap("palette-level1-hardware.png");
    const auto state=flo::encodeState(m);
    const auto hardware=app.pixels;
    app.paletteProfile=flo::PaletteProfile::linear;
    snap("palette-level1-linear.png");
    require(app.pixels!=hardware,"palette profile must change host pixels");
    require(flo::encodeState(m)==state,"palette profile modified state bytes");
    app.paletteProfile=flo::PaletteProfile::ef9369;
    app.renderCurrent();
    require(app.pixels==hardware,"live toggle failed to restore identical hardware pixels");

    app.keyboardDirections=247;
    for(unsigned i=0;i<100;++i) tick();
    app.keyboardDirections=255;
    snap("rapid-level1-right.png");
    require(maxBatch>1 && acceleratedFrames>100,"no actual acceleration");
    std::cout<<"tick_calls="<<totalTicks<<" batch_calls="<<activeTicks<<" max_batch="<<maxBatch<<" batch_frames="<<acceleratedFrames<<" total_frames="<<totalFrames<<" compute_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-wall).count()<<"\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}

#include "machine.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void save(const char* path,const flo::Bytes& data) {
    std::ofstream out(path,std::ios::binary);
    if (!out.write(reinterpret_cast<const char*>(data.data()),data.size()).flush())
        throw std::runtime_error("Unable to write test tape");
}
void playbackOnOutput(flo::Machine& m,const flo::Bytes& pulses,bool fast) {
    // Program PIA PA6 as output and feed the same FM waveform that the
    // cassette reader expects. Bus::write/idle exercise live recording.
    m.bus.write(0xa7c2,0);
    m.bus.write(0xa7c0,0x40);
    m.bus.write(0xa7c2,4);
    m.startTapeRecording();
    std::uint64_t elapsed=0;
    for (unsigned sample:pulses) {
        const auto count=fast?(elapsed++%4==0?209:208):(elapsed++%2==0?417:416);
        m.bus.write(0xa7c0,sample?0x40:0);
        for (int i=1;i<count;++i) m.bus.idle();
    }
}
}
int main(int argc,char** argv) try {
    require(argc==4 || argc==5,"usage: tape_verify import|export|record|reject <input> <output> [fast]");
    const std::string_view command=argv[1];
    const bool fast=argc==5 && std::string_view(argv[4])=="fast";
    const auto bytes=flo::readFile(argv[2],flo::wavCassetteLimit);
    flo::Machine m;
    if (fast) {
        // Tests the speed flag, not proprietary firmware.
        m.bus.firmware.assign(65536,0);
    }
    if (command=="reject") {
        try { m.loadTape(bytes,false); }
        catch (const std::runtime_error&) { return 0; }
        throw std::runtime_error("Invalid WAV accepted");
    }
    m.loadTape(bytes,false);
    if (command=="export") {
        save(argv[3],m.exportTapeWav());
    } else if (command=="import") {
        save(argv[3],m.exportTape());
    } else if (command=="record") {
        const auto waveform=m.bus.wave;
        playbackOnOutput(m,waveform,fast);
        require(m.bus.tapeRecorder.has_value() && !m.bus.playing,"Recorder did not start");
        m.stopTape();
        require(!m.bus.tapeRecorder.has_value() && !m.bus.playing,"Recorder did not stop");
        save(argv[3],m.exportTape());
    } else throw std::runtime_error("Unknown command");
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }

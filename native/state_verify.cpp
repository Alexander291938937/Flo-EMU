#include "state.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

int main(int argc,char** argv) try {
    if (argc!=4 && argc!=5) throw std::runtime_error("usage: flo_state_verify save|copy|reject input output [password]");
    flo::Machine m;
    flo::Bytes cartridge(100);
    for (unsigned i=0;i<cartridge.size();++i) cartridge[i]=static_cast<std::uint8_t>(i);
    m.bus.cartridge.emplace(std::move(cartridge),flo::CartKind::standard);
    const std::string_view command=argv[1], password=argc==5?argv[4]:"";
    if (command=="save") {
        m.loadTape({1,1,0x3c,0x5a,1,4,1,2,253},false);
        m.bus.playing=true;
        m.bus.audio.enabled=true;
        m.runFrame();
    } else if (command=="reject") {
        const auto initial=flo::encodeState(m);
        try {
            flo::decodeState(m,flo::readFile(argv[2],flo::stateMaxSize),password);
        } catch (const std::runtime_error&) {
            if (initial!=flo::encodeState(m)) throw std::runtime_error("Failed import mutated machine");
            return 0;
        }
        throw std::runtime_error("Malformed state unexpectedly accepted");
    } else if (command=="copy") {
        flo::decodeState(m,flo::readFile(argv[2],flo::stateMaxSize),password);
    } else throw std::runtime_error("Unknown command");
    const auto out=flo::encodeState(m,password);
    std::ofstream file(argv[3],std::ios::binary);
    if (!file.write(reinterpret_cast<const char*>(out.data()),out.size()).flush())
        throw std::runtime_error("Could not write result");
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }

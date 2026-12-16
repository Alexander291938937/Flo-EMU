#pragma once
#include "cpu.hpp"
#include <filesystem>

namespace flo {
struct Machine {
    Bus bus;
    Cpu cpu{bus};
    Machine();
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;
    void reset(Bytes firmware = {}, Model model = Model::pc128);
    void setupDemo();
    void runFrame();
    void loadProgram(const Bytes& data, int address);
    void loadTape(const Bytes& data, bool direct);
    void startTapeRecording();
    void stopTape();
    const Bytes& exportTape();
    Bytes exportTapeWav();
    void render(std::uint32_t* pixels) const; // 640 × 200, 0x00RRGGBB
};
Bytes readFile(const std::filesystem::path& path, std::size_t limit);
int selfTest();
void benchmark();
}

#pragma once
#include "cpu.hpp"
#include "display.hpp"
#include <filesystem>
#include <string>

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
    // Returns true only for instant BIN loading. A multi-stage BIN may fall back
    // to sequential tape mounting when explicitly allowed by the caller.
    bool loadTape(const Bytes& data, bool direct, bool allowSequentialFallback = false);
    std::wstring tapeBootCommand() const;
    void startTapeRecording();
    void stopTape();
    const Bytes& exportTape();
    Bytes exportTapeWav();
    void render(std::uint32_t* pixels,PaletteProfile profile=PaletteProfile::linear) const; // 640 × 200, 0x00RRGGBB
};
// Validate the monitor reset vectors in both system ROM banks.
bool hasPc128ResetVectors(const Bytes& data);
// Recognize the clean-room PC128OPN bank header, independently of its hash.
bool isOpenPc128Rom(const Bytes& data);
// The v1 menu supports BASIC 1.0, parameter menu and M/K letter shortcuts.
bool hasOpenPc128V1Menu(const Bytes& data);
Bytes readFile(const std::filesystem::path& path, std::size_t limit);
int selfTest();
void benchmark();
}

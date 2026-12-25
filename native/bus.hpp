#pragma once
#include "tape.hpp"
#include "sn76489.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace flo {
using Bytes = std::vector<std::uint8_t>;
inline constexpr int frameCycles = 312 * 64;
struct Port {
    int control{}, ddr{}, latch{}, pending{};
    int pins() const { return ddr & latch; }
    int read(int external, bool effects);
    void write(int value);
};
enum class Model { pc128, mo6, mo5nr };
enum class CartKind { standard, flash, cpu };
struct Cartridge {
    Bytes data;
    CartKind kind;
    int banks{}, bank{};
    std::size_t originalSize{};
    Cartridge(Bytes bytes, CartKind kind);
    int read(int address, bool effects, int legacyBank = -1);
};
struct Disk {
    Bytes data, expansion;
    int side{};
    bool writable{}, dirty{};
    Disk(Bytes bytes, Bytes controller, bool writable);
};
struct AudioMixer {
    static constexpr int sampleRate = 48000;
    static constexpr int clockRate = 1000000;
    int samplePhase{};
    double dc{};
    double tapeLevel{0.1}, volume{0.45};
    bool enabled{};
    std::vector<std::int16_t> pcm;
    void tick(int dac, int buzzer, int tape, double psg=0);
};
struct Bus {
    Bytes firmware, wave;
    std::array<std::uint8_t, 128 * 1024> ram{};
    std::array<std::uint8_t, 32> palette{};
    std::array<int, 9> keys{};
    std::array<Port, 4> ports{};
    std::optional<Cartridge> cartridge;
    std::optional<Disk> disk;
    AudioMixer audio;
    Sn76489 psg;
    Bytes tapeData;
    std::optional<TapeRecorder> tapeRecorder;
    bool directTape{};
    int demoMode{123};
    Model model{Model::pc128};
    std::uint64_t cycles{}, frames{}, position{};
    int phase{}, index{}, sys1{}, sys2{}, cart{}, legacy{}, page{}, mode{}, pen{}, signal{};
    int directions{255}, buttons{255};
    bool playing{};
    bool tapeMotorOn() const { return firmware.empty() || (ports[0].control & 0x38)==0x30; }
    bool tapeReading() const { return playing && !wave.empty() && tapeMotorOn(); }
    std::uint64_t tapePulse() const { return position*(firmware.empty()?2:4)/833; }
    bool irq() const { return ports[1].pending && (ports[1].control & 1); }
    bool firq() const { return false; }
    void idle();
    int ramOffset(int address) const;
    bool legacyCart() const;
    int cartOffset(int address, bool writing = false) const;
    int portRead(int address, bool effects);
    void portWrite(int address, int value);
    int peek(int address, bool effects = false);
    int read(int address);
    void write(int address, int value);
    void serviceDisk(int& cc);
};
}

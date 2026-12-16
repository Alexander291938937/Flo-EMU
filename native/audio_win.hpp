#pragma once

#include <windows.h>
#include <mmsystem.h>
#include <array>
#include <cstdint>
#include <vector>

namespace flo {
// Single producer on the window thread. WinMM consumes fixed-lifetime buffers
// asynchronously; the window never waits for a slot to become free.
class WaveOutput {
public:
    WaveOutput() = default;
    ~WaveOutput() { close(); }
    WaveOutput(const WaveOutput&) = delete;
    WaveOutput& operator=(const WaveOutput&) = delete;
    bool open() noexcept;
    void close() noexcept;
    void flush() noexcept;
    bool active() const noexcept { return device_ != nullptr; }
    void submit(const std::vector<std::int16_t>& pcm) noexcept;
private:
    struct Buffer {
        WAVEHDR header{};
        std::array<std::int16_t,1024> pcm{};
    };
    HWAVEOUT device_{};
    std::array<Buffer,4> buffers_{};
    std::size_t next_{};
};
}

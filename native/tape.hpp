#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace flo {
inline constexpr std::size_t cassetteLimit=1000000;
inline constexpr std::size_t wavCassetteLimit=32000000;

class TapeRecorder {
public:
    explicit TapeRecorder(bool fast,std::uint64_t at=0,bool level=false)
        : period_(fast?416.5:833.),last_(at),level_(level) {}
    void sample(std::uint64_t cycles,bool level);
    void edge(double interval);
    std::vector<std::uint8_t> finish();
    double period() const { return period_; }
private:
    void complete();
    std::size_t blockSize() const;
    double period_;
    std::uint64_t last_;
    bool level_,half_{},extended_{};
    unsigned shift_{},bits_{};
    enum class Problem { none, checksum, tooLong } problem_{};
    std::vector<std::uint8_t> tape_,block_;
};

bool isWavCassette(const std::vector<std::uint8_t>& data);
std::vector<std::uint8_t> cassetteFromWav(const std::vector<std::uint8_t>& data);
std::vector<std::uint8_t> cassetteToWav(const std::vector<std::uint8_t>& pulses,bool fast);
}

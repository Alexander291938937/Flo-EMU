#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace flo {
// The caller controls lifetime and calls submit() on the UI/emulation thread.
// The worker owns encoders and disk I/O. Stop drains the bounded queue.
class VideoRecorder {
public:
    VideoRecorder();
    ~VideoRecorder();
    VideoRecorder(const VideoRecorder&)=delete;
    VideoRecorder& operator=(const VideoRecorder&)=delete;
    void start(const std::filesystem::path&);
    void stop();
    bool active() const;
    bool needsAudio() const;
    // True when the time limit is reached, or the worker cannot keep up.
    // Always call stop() in that case, which surfaces worker failures.
    bool submit(const std::vector<std::uint32_t>&,const std::vector<std::int16_t>&);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}

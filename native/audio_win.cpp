#include "audio_win.hpp"
#include "bus.hpp"
#include <algorithm>

namespace flo {
bool WaveOutput::open() noexcept {
    if (active()) return true;
    WAVEFORMATEX format{};
    format.wFormatTag=WAVE_FORMAT_PCM;
    format.nChannels=1;
    format.nSamplesPerSec=AudioMixer::sampleRate;
    format.wBitsPerSample=16;
    format.nBlockAlign=sizeof(std::int16_t);
    format.nAvgBytesPerSec=format.nSamplesPerSec*format.nBlockAlign;
    HWAVEOUT device{};
    if (waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)
        return false;
    device_=device;
    for (auto& b:buffers_) {
        b.header={};
        b.header.lpData=reinterpret_cast<LPSTR>(b.pcm.data());
        b.header.dwBufferLength=static_cast<DWORD>(sizeof b.pcm);
        if (waveOutPrepareHeader(device_,&b.header,sizeof b.header)!=MMSYSERR_NOERROR) {
            close();
            return false;
        }
    }
    return true;
}

void WaveOutput::flush() noexcept {
    if (!active()) return;
    waveOutReset(device_);
    next_=0;
}

void WaveOutput::close() noexcept {
    if (!active()) return;
    flush();
    for (auto& b:buffers_) {
        if (b.header.dwFlags & WHDR_PREPARED)
            waveOutUnprepareHeader(device_,&b.header,sizeof b.header);
        b.header={};
    }
    waveOutClose(device_);
    device_=nullptr;
}

void WaveOutput::submit(const std::vector<std::int16_t>& pcm) noexcept {
    if (!active()) return;
    std::size_t sent=0;
    while (sent<pcm.size()) {
        auto slot=next_;
        for (std::size_t i=0;i<buffers_.size();++i) {
            if (!(buffers_[slot].header.dwFlags & WHDR_INQUEUE)) break;
            slot=(slot+1)%buffers_.size();
        }
        auto& b=buffers_[slot];
        if (b.header.dwFlags & WHDR_INQUEUE) return;
        const auto count=std::min(pcm.size()-sent,b.pcm.size());
        std::copy_n(pcm.data()+sent,count,b.pcm.begin());
        b.header.dwBufferLength=static_cast<DWORD>(count*sizeof(std::int16_t));
        if (waveOutWrite(device_,&b.header,sizeof b.header)!=MMSYSERR_NOERROR) {
            close();
            return;
        }
        next_=(slot+1)%buffers_.size();
        sent+=count;
    }
}
}

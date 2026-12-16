#include "tape.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <string_view>

namespace flo {
namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint32_t little(const Bytes& data,std::size_t offset,unsigned count) {
    std::uint32_t n=0;
    for (unsigned i=0;i<count;++i) n|=std::uint32_t(data[offset+i])<<(i*8);
    return n;
}
bool fourcc(const Bytes& data,std::size_t pos,std::string_view key) {
    return pos<=data.size() && key.size()<=data.size()-pos &&
           std::equal(key.begin(),key.end(),data.begin()+pos);
}
void appendLE(Bytes& data,std::uint32_t n,unsigned count) {
    for (unsigned i=0;i<count;++i) data.push_back(static_cast<std::uint8_t>(n>>(i*8)));
}
}

void TapeRecorder::sample(std::uint64_t cycles,bool level) {
    if (level!=level_) {
        if (cycles>=last_) edge(static_cast<double>(cycles-last_)/period_);
        last_=cycles;
        level_=level;
    }
}
std::size_t TapeRecorder::blockSize() const {
    // Older K7 stores (size-1) bytes after the size field; the extended
    // header (000F) uses exactly "size" bytes for all blocks in the tape.
    return (extended_?4:3)+(block_[3]?block_[3]:256);
}
void TapeRecorder::complete() {
    if (bits_==7 && block_.size()>=4 && block_.size()+1==blockSize()) {
        const auto last=(-std::accumulate(block_.begin()+4,block_.end(),0))&255;
        if ((shift_&127)==(static_cast<unsigned>(last)>>1) && half_==bool(last&1))
            edge(half_?0.5:1);
    }
}
void TapeRecorder::edge(double interval) {
    if (problem_!=Problem::none || interval<0.25) return;
    if (interval>1.34) {
        complete();
        bits_=shift_=0;
        half_=false;
        block_.clear();
        return;
    }
    const bool shortPulse=interval<0.73;
    if (shortPulse && !half_) { half_=true; return; }
    half_=false;
    shift_=((shift_<<1)|shortPulse)&65535;
    if (block_.empty()) {
        if (shift_==0x3c5a) { block_={0x3c,0x5a}; bits_=0; }
        return;
    }
    if (++bits_<8) return;
    bits_=0;
    block_.push_back(static_cast<std::uint8_t>(shift_));
    if (block_.size()==3 && block_[2]!=0 && block_[2]!=1 && block_[2]!=255) {
        block_.clear(); return;
    }
    if (block_.size()==4 && tape_.empty()) extended_=block_[2]==0 && block_[3]==15;
    if (block_.size()>=4 && block_.size()==blockSize()) {
        if (std::accumulate(block_.begin()+4,block_.end(),0)&255)
            problem_=Problem::checksum;
        else if (tape_.size()+10+block_.size()>cassetteLimit)
            problem_=Problem::tooLong;
        else {
            tape_.insert(tape_.end(),10,1);
            tape_.insert(tape_.end(),block_.begin(),block_.end());
        }
        block_.clear();
    }
}
Bytes TapeRecorder::finish() {
    complete();
    if (problem_==Problem::checksum) throw std::runtime_error("Blocco audio danneggiato");
    if (problem_==Problem::tooLong) throw std::runtime_error("Registrazione oltre 1 MB");
    if (tape_.empty() || !block_.empty()) throw std::runtime_error("Nastro incompleto o segnale assente");
    return std::move(tape_);
}
bool isWavCassette(const Bytes& data) { return fourcc(data,0,"RIFF"); }
Bytes cassetteFromWav(const Bytes& data) {
    if (data.size()<12 || data.size()>wavCassetteLimit || !isWavCassette(data) || !fourcc(data,8,"WAVE"))
        throw std::runtime_error("WAV non valido");
    const auto riff=little(data,4,4);
    if (riff<4 || riff>data.size()-8) throw std::runtime_error("WAV incompleto");
    const std::size_t end=std::size_t(riff)+8;
    unsigned width=0,rate=0,channels=0;
    std::size_t audio=0, bytes=0;
    for (std::size_t pos=12; pos+8<=end;) {
        const auto size=little(data,pos+4,4);
        const auto content=pos+8;
        if (size>end-content) throw std::runtime_error("WAV incompleto");
        if (fourcc(data,pos,"fmt ")) {
            if (size<16 || width!=0) throw std::runtime_error("Intestazione WAV non valida");
            const auto code=little(data,content,2);
            channels=little(data,content+2,2);
            rate=little(data,content+4,4);
            const auto sampleBits=little(data,content+14,2);
            const unsigned align=little(data,content+12,2);
            constexpr std::array<std::uint8_t,16> pcmSubtype{1,0,0,0,0,0,16,0,128,0,0,170,0,56,155,113};
            const bool pcm=code==1 || (code==0xfffe && size>=40 && little(data,content+16,2)>=22 &&
                std::equal(pcmSubtype.begin(),pcmSubtype.end(),data.begin()+content+24));
            if (!pcm || channels<1 || channels>2 || rate<11025 || rate>192000 ||
                (sampleBits!=8 && sampleBits!=16) || align!=channels*(sampleBits/8))
                throw std::runtime_error("Atteso WAV PCM mono/stereo 8 o 16 bit");
            width=sampleBits/8;
        } else if (fourcc(data,pos,"data")) {
            if (!width || size%(width*channels)!=0) throw std::runtime_error("Dati WAV non validi");
            audio=content;
            bytes=size;
            break;
        }
        pos=content+size+(size&1u);
    }
    if (bytes==0) throw std::runtime_error("Nessun campione nel WAV");
    const auto stride=width*channels;
    for (bool fast:{false,true}) {
        TapeRecorder reader(fast);
        double offset=0,envelope=0;
        std::size_t last=0;
        bool high=false;
        const double period=reader.period()*rate/1000000;
        for (std::size_t i=0;i<bytes/stride;++i) {
            const auto pos=audio+i*stride;
            const auto value=static_cast<int>(little(data,pos,width));
            const double sample=width==1?(value-128)/128.:(value>=32768?value-65536:value)/32768.;
            offset+=(sample-offset)*35/rate;
            const double signal=sample-offset;
            envelope=std::max(std::abs(signal),envelope*(1-20./rate));
            const double threshold=std::max(0.025,envelope*0.32);
            if ((high?signal< -threshold:signal>threshold) &&
                static_cast<double>(i-last)>=0.25*period) {
                reader.edge(static_cast<double>(i-last)/period);
                high=!high;
                last=i;
            }
        }
        try { return reader.finish(); }
        catch (const std::runtime_error&) { if (fast) throw; }
    }
    throw std::runtime_error("Nastro incompleto o segnale assente");
}
Bytes cassetteToWav(const Bytes& pulses,bool fast) {
    constexpr unsigned rate=48000;
    const unsigned perPulse=fast?10:20;
    if (pulses.empty()) throw std::runtime_error("Nessuna cassetta inserita");
    if (pulses.size()>(wavCassetteLimit-44)/perPulse)
        throw std::runtime_error("Esportazione WAV oltre 32 MB; usa K7");
    const auto dataSize=static_cast<std::uint32_t>(pulses.size()*perPulse);
    Bytes out={'R','I','F','F'};
    out.reserve(44+dataSize);
    appendLE(out,36+dataSize,4);
    out.insert(out.end(),{'W','A','V','E','f','m','t',' '});
    appendLE(out,16,4);
    appendLE(out,1,2); appendLE(out,1,2);
    appendLE(out,rate,4); appendLE(out,rate,4);
    appendLE(out,1,2); appendLE(out,8,2);
    out.insert(out.end(),{'d','a','t','a'});
    appendLE(out,dataSize,4);
    for (auto pulse:pulses) out.insert(out.end(),perPulse,pulse?225:25);
    return out;
}
}

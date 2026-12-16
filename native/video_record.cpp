#include "video_record.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <cwctype>
#include <deque>
#include <fstream>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#ifdef FLO_WITH_WEBM
#include <opus/opus.h>
#include <vpx/vp8cx.h>
#include <vpx/vpx_encoder.h>
#endif

namespace flo {
namespace {
constexpr int W=640, H=400, inputH=200;
using Bytes=std::vector<std::uint8_t>;
struct Frame { int number; std::vector<std::uint32_t> rgb; std::vector<std::int16_t> pcm; };
void write(std::ostream& out,const Bytes& data) {
    out.write(reinterpret_cast<const char*>(data.data()),static_cast<std::streamsize>(data.size()));
}
class Encoder {
public:
    virtual ~Encoder()=default;
    virtual void add(const Frame&)=0;
    virtual void finish()=0;
};

// GIF89a. Fixed RGB332 palette, 10 fps, nearest-neighbor vertical doubling.
class Gif final:public Encoder {
    std::ostream& out;
public:
    explicit Gif(std::ostream& stream):out(stream) {
        Bytes header={'G','I','F','8','9','a',0x80,2,0x90,1,0xF7,0,0};
        for(int i=0;i<256;++i) {
            header.push_back((i>>5)*255/7);
            header.push_back(((i>>2)&7)*255/7);
            header.push_back((i&3)*255/3);
        }
        const Bytes loop={0x21,0xFF,11,'N','E','T','S','C','A','P','E','2','.','0',3,1,0,0,0};
        header.insert(header.end(),loop.begin(),loop.end());
        write(out,header);
    }
    void add(const Frame& frame) override {
        write(out,{0x21,0xF9,4,0x04,10,0,0,0,0x2C,0,0,0,0,0x80,2,0x90,1,0,8});
        // LZW map indexed by (prefix code, next symbol). Generational reset
        // avoids clearing one MiB of entries for every dictionary reset.
        static constexpr int clear=256, end=257, reserve=258;
        std::vector<std::uint16_t> codes(4096*256), generation(4096*256);
        std::uint16_t epoch=1;
        int bits=9, next=reserve, prefix=-1;
        unsigned buffer=0, count=0;
        Bytes packed;
        packed.reserve(W*H/2);
        auto emit=[&](int code) {
            buffer|=static_cast<unsigned>(code)<<count;
            count+=bits;
            while(count>=8) { packed.push_back(buffer&255); buffer>>=8; count-=8; }
        };
        emit(clear);
        for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
            auto p=frame.rgb[(y/2)*W+x];
            const int index=((p>>16)&0xE0)|((p>>11)&0x1C)|((p>>6)&3);
            if(prefix<0) { prefix=index; continue; }
            const auto key=prefix*256+index;
            if(generation[key]==epoch) { prefix=codes[key]; continue; }
            emit(prefix);
            if(next<4096) {
                generation[key]=epoch; codes[key]=static_cast<std::uint16_t>(next++);
                if(next==(1<<bits)+1 && bits<12) ++bits;
            } else {
                emit(clear); ++epoch; bits=9; next=reserve;
            }
            prefix=index;
        }
        emit(prefix);
        if(next==(1<<bits) && bits<12) ++bits;
        emit(end);
        if(count) packed.push_back(buffer&255);
        for(std::size_t n=0;n<packed.size();) {
            const auto take=std::min<std::size_t>(255,packed.size()-n);
            out.put(static_cast<char>(take));
            out.write(reinterpret_cast<const char*>(packed.data()+n),static_cast<std::streamsize>(take));
            n+=take;
        }
        out.put(0);
    }
    void finish() override { out.put(0x3B); }
};

#ifdef FLO_WITH_WEBM
// Small, bounded WebM writer based on RFC 9559 (EBML) and Xiph's Opus mapping.
// Seekhead/cues index only video keyframes; keyframes start a new cluster.
void append(Bytes& to,const Bytes& from) { to.insert(to.end(),from.begin(),from.end()); }
Bytes ube(std::uint64_t value,std::size_t width=0) {
    if(!width) { width=1; while(width<8 && value>>(width*8)) ++width; }
    Bytes b(width);
    for(std::size_t i=0;i<width;++i) b[width-1-i]=static_cast<std::uint8_t>(value>>(i*8));
    return b;
}
Bytes ebmlLength(std::uint64_t value,std::size_t width=0) {
    if(!width) { width=1; while(value>=(std::uint64_t{1}<<(7*width))-1 && width<8) ++width; }
    return ube(value|(std::uint64_t{1}<<(7*width)),width);
}
Bytes item(unsigned id,const Bytes& payload) {
    Bytes out=ube(id);
    append(out,ebmlLength(payload.size()));
    append(out,payload);
    return out;
}
void element(Bytes& to,unsigned id,std::uint64_t value,std::size_t width=0) { append(to,item(id,ube(value,width))); }
void stringItem(Bytes& to,unsigned id,const std::string& value) {
    append(to,item(id,Bytes(value.begin(),value.end())));
}
std::uint64_t floatValue(double value) {
    std::uint64_t bits{};
    static_assert(sizeof bits==sizeof value);
    std::memcpy(&bits,&value,sizeof bits);
    return bits;
}
struct Vpx {
    vpx_codec_ctx_t codec{};
    vpx_image_t image{};
    bool initialized{}, allocated{};
    ~Vpx() { if(initialized) vpx_codec_destroy(&codec); if(allocated) vpx_img_free(&image); }
};
class Webm final:public Encoder {
    std::ostream& out;
    Vpx v;
    std::unique_ptr<OpusEncoder,decltype(&opus_encoder_destroy)> a{nullptr,opus_encoder_destroy};
    Bytes cluster;
    std::vector<std::pair<std::int64_t,std::uint64_t>> cues;
    std::streamoff segmentStart{}, cueSeekOffset{}, durationOffset{};
    int clusterTimestamp=-1, lastVideo=-1;
    bool cueCluster=false;
    std::array<std::int16_t,960> pending{};
    std::size_t audioFill{};
    std::int64_t audioSamples{};
    int audioDelay{};
    static int videoTimestamp(int number) { return (number*19968+500)/1000; }
    std::streamoff position() { return static_cast<std::streamoff>(out.tellp()); }
    void putNumbersThenReturn(std::streamoff offset,const Bytes& fields) {
        const auto restore=position();
        out.seekp(offset); write(out,fields); out.seekp(restore);
    }
    void clusterFlush() {
        if(clusterTimestamp<0) return;
        if(cueCluster) cues.emplace_back(clusterTimestamp,static_cast<std::uint64_t>(position()-segmentStart));
        write(out,item(0x1F43B675,cluster));
        cluster.clear();
        clusterTimestamp=-1;
    }
    void beginCluster(int timestamp,bool cue) {
        clusterFlush();
        clusterTimestamp=timestamp;
        cueCluster=cue;
        element(cluster,0xE7,static_cast<unsigned>(timestamp));
    }
    void block(int track,int timestamp,bool key,const unsigned char* bytes,std::size_t size) {
        if(clusterTimestamp<0 || timestamp-clusterTimestamp>2000) beginCluster(timestamp,false);
        const auto delta=static_cast<std::uint16_t>(timestamp-clusterTimestamp);
        Bytes payload={static_cast<std::uint8_t>(0x80|track),static_cast<std::uint8_t>(delta>>8),
                       static_cast<std::uint8_t>(delta),static_cast<std::uint8_t>(key?0x80:0)};
        payload.insert(payload.end(),bytes,bytes+size);
        append(cluster,item(0xA3,payload));
    }
    void emitAudio() {
        std::array<unsigned char,4096> packet{};
        const auto n=opus_encode(a.get(),pending.data(),static_cast<int>(pending.size()),packet.data(),static_cast<int>(packet.size()));
        if(n<0) throw std::runtime_error("Codifica audio Opus non riuscita.");
        block(2,static_cast<int>((audioSamples+24)/48),true,packet.data(),static_cast<std::size_t>(n));
        audioSamples+=pending.size();
        audioFill=0;
    }
    void feedAudio(const Frame& frame) {
        // The bus runs at 1 MHz and generates an exact 48 kHz sample stream;
        // audio block timing is counted independently from video milliseconds.
        for(auto sample:frame.pcm) {
            pending[audioFill++]=sample;
            if(audioFill==pending.size()) emitAudio();
        }
    }
public:
    explicit Webm(std::ostream& stream):out(stream) {
        auto codec=vpx_codec_vp8_cx();
        vpx_codec_enc_cfg_t config{};
        if(vpx_codec_enc_config_default(codec,&config,0)!=VPX_CODEC_OK)
            throw std::runtime_error("Impostazioni VP8 non disponibili.");
        config.g_w=W; config.g_h=H; config.g_timebase={312,15625};
        config.rc_target_bitrate=900; config.g_lag_in_frames=0;
        config.g_threads=2; config.kf_max_dist=50;
        if(vpx_codec_enc_init(&v.codec,codec,&config,0)!=VPX_CODEC_OK)
            throw std::runtime_error("Codificatore VP8 non disponibile.");
        v.initialized=true;
        vpx_codec_control(&v.codec,VP8E_SET_CPUUSED,8);
        if(!vpx_img_alloc(&v.image,VPX_IMG_FMT_I420,W,H,1))
            throw std::runtime_error("Memoria fotogramma non disponibile.");
        v.allocated=true;
        int result{};
        a.reset(opus_encoder_create(48000,1,OPUS_APPLICATION_AUDIO,&result));
        if(!a || result!=OPUS_OK || opus_encoder_ctl(a.get(),OPUS_GET_LOOKAHEAD(&audioDelay))!=OPUS_OK)
            throw std::runtime_error("Codificatore Opus non disponibile.");
        opus_encoder_ctl(a.get(),OPUS_SET_BITRATE(64000));
        Bytes header;
        element(header,0x4286,1); element(header,0x42F7,1);
        element(header,0x42F2,4); element(header,0x42F3,8);
        stringItem(header,0x4282,"webm"); element(header,0x4287,4); element(header,0x4285,2);
        write(out,item(0x1A45DFA3,header));
        write(out,{0x18,0x53,0x80,0x67,0x01,0xff,0xff,0xff,0xff,0xff,0xff,0xff});
        segmentStart=position();
        Bytes seek;
        append(seek,item(0x53AB,ube(0x1C53BB6B)));
        element(seek,0x53AC,0,8);
        const auto seekHead=item(0x114D9B74,item(0x4DBB,seek));
        cueSeekOffset=position()+static_cast<std::streamoff>(seekHead.size())-8;
        write(out,seekHead);
        Bytes info;
        element(info,0x2AD7B1,1000000); stringItem(info,0x4D80,"Flo-EMU"); stringItem(info,0x5741,"Flo-EMU");
        element(info,0x4489,floatValue(0.),8);
        const auto inf=item(0x1549A966,info);
        durationOffset=position()+static_cast<std::streamoff>(inf.size())-8;
        write(out,inf);
        Bytes video,visual;
        element(video,0xD7,1); element(video,0x73C5,1); element(video,0x83,1);
        element(video,0x9C,0); element(video,0x23E383,19968000); stringItem(video,0x86,"V_VP8");
        element(visual,0xB0,W); element(visual,0xBA,H); append(video,item(0xE0,visual));
        Bytes audio,sound,tracks;
        element(audio,0xD7,2); element(audio,0x73C5,2); element(audio,0x83,2);
        element(audio,0x9C,0); stringItem(audio,0x86,"A_OPUS");
        element(audio,0x56AA,static_cast<std::uint64_t>(audioDelay)*1000000000/48000);
        element(audio,0x56BB,80000000);
        Bytes opusHead={'O','p','u','s','H','e','a','d',1,1,static_cast<std::uint8_t>(audioDelay),
                        static_cast<std::uint8_t>(audioDelay>>8),0x80,0xBB,0,0,0,0,0};
        append(audio,item(0x63A2,opusHead));
        element(sound,0xB5,floatValue(48000.),8); element(sound,0x9F,1);
        append(audio,item(0xE1,sound)); append(tracks,item(0xAE,video)); append(tracks,item(0xAE,audio));
        write(out,item(0x1654AE6B,tracks));
    }
    void add(const Frame& frame) override {
        for(int y=0;y<inputH;++y) {
            auto* y0=v.image.planes[0]+y*2*v.image.stride[0];
            auto* y1=y0+v.image.stride[0];
            auto* u=v.image.planes[1]+y*v.image.stride[1];
            auto* vplane=v.image.planes[2]+y*v.image.stride[2];
            int pr=0,pg=0,pb=0;
            for(int x=0;x<W;++x) {
                const auto p=frame.rgb[y*W+x];
                const int r=(p>>16)&255,g=(p>>8)&255,b=p&255;
                y0[x]=y1[x]=static_cast<std::uint8_t>(((66*r+129*g+25*b+128)>>8)+16);
                if(x%2) {
                    const int sr=(r+pr)/2, sg=(g+pg)/2, sb=(b+pb)/2;
                    u[x/2]=static_cast<std::uint8_t>(((-38*sr-74*sg+112*sb+128)>>8)+128);
                    vplane[x/2]=static_cast<std::uint8_t>(((112*sr-94*sg-18*sb+128)>>8)+128);
                } else { pr=r;pg=g;pb=b; }
            }
        }
        lastVideo=frame.number;
        const auto flag=frame.number%50==0?VPX_EFLAG_FORCE_KF:0;
        if(vpx_codec_encode(&v.codec,&v.image,frame.number,1,flag,VPX_DL_REALTIME)!=VPX_CODEC_OK)
            throw std::runtime_error("Codifica video VP8 non riuscita.");
        vpx_codec_iter_t iter=nullptr;
        while(const auto* pkt=vpx_codec_get_cx_data(&v.codec,&iter)) {
            if(pkt->kind!=VPX_CODEC_CX_FRAME_PKT) continue;
            const auto timestamp=videoTimestamp(static_cast<int>(pkt->data.frame.pts));
            const bool key=(pkt->data.frame.flags&VPX_FRAME_IS_KEY)!=0;
            if(key) beginCluster(timestamp,true);
            block(1,timestamp,key,static_cast<const unsigned char*>(pkt->data.frame.buf),pkt->data.frame.sz);
        }
        feedAudio(frame);
    }
    void finish() override {
        // Flush enough trailing silence for the encoder delay. Playback is
        // bounded by the Segment duration, which tracks the emulated video.
        if(audioFill || audioSamples) {
            if(pending.size()-audioFill<static_cast<std::size_t>(audioDelay)) {
                std::fill(pending.begin()+audioFill,pending.end(),0);
                emitAudio();
            }
            std::fill(pending.begin()+audioFill,pending.end(),0);
            emitAudio();
        }
        clusterFlush();
        const auto cuePos=position()-segmentStart;
        Bytes cueList;
        for(auto [time,pos]:cues) {
            Bytes cue, track;
            element(track,0xF7,1); element(track,0xF1,pos);
            element(cue,0xB3,static_cast<std::uint64_t>(time));
            append(cue,item(0xB7,track)); append(cueList,item(0xBB,cue));
        }
        write(out,item(0x1C53BB6B,cueList));
        putNumbersThenReturn(cueSeekOffset,ube(cuePos,8));
        putNumbersThenReturn(durationOffset,ube(floatValue((lastVideo+1)*19.968),8));
    }
};
#endif
}

struct VideoRecorder::Impl {
    std::thread worker;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Frame> queue;
    std::array<char,512> error{};
    bool closing=false, overflow=false;
    bool webm=false;
    int submitted=0;

    void run(std::filesystem::path destination) noexcept {
        std::filesystem::path tmp;
        try {
            auto token=std::random_device{}();
            tmp=destination; tmp+=L".part-"+std::to_wstring(token);
            std::ofstream out(tmp,std::ios::binary);
            if(!out) throw std::runtime_error("Impossibile creare il file video.");
            out.exceptions(std::ios::failbit|std::ios::badbit);
            std::unique_ptr<Encoder> encoder;
#ifdef FLO_WITH_WEBM
            if(webm) encoder=std::make_unique<Webm>(out);
            else
#endif
                encoder=std::make_unique<Gif>(out);
            bool written=false;
            for(;;) {
                Frame f;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    cv.wait(lock,[&]{ return closing || !queue.empty(); });
                    if(queue.empty()) break;
                    f=std::move(queue.front()); queue.pop_front();
                }
                encoder->add(f); written=true;
            }
            if(!written) throw std::runtime_error("Nessun fotogramma registrato.");
            encoder->finish(); encoder.reset(); out.close();
#ifdef _WIN32
            if(!MoveFileExW(tmp.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Impossibile salvare il file video.");
#else
            std::filesystem::rename(tmp,destination);
#endif
        } catch(const std::exception& e) {
            fail(tmp,e.what());
        } catch(...) {
            fail(tmp,"Registrazione non riuscita.");
        }
    }
    void fail(const std::filesystem::path& tmp,const char* message) noexcept {
        {
            std::lock_guard<std::mutex> lock(mutex);
            std::strncpy(error.data(),message && *message?message:"Registrazione non riuscita.",error.size()-1);
        }
        if(!tmp.empty()) { std::error_code ec; std::filesystem::remove(tmp,ec); }
    }
};
VideoRecorder::VideoRecorder()=default;
VideoRecorder::~VideoRecorder() { try { stop(); } catch(...) {} }
void VideoRecorder::start(const std::filesystem::path& path) {
    if(active()) throw std::runtime_error("Termina prima la registrazione.");
    auto extension=path.extension().wstring();
    for(auto& c:extension) c=static_cast<wchar_t>(std::towlower(c));
    if(extension!=L".gif" && extension!=L".webm") throw std::runtime_error("Scegli un file GIF o WebM.");
#ifndef FLO_WITH_WEBM
    if(extension==L".webm") throw std::runtime_error("Questo build non include la registrazione WebM.");
#endif
    impl_=std::make_unique<Impl>();
    impl_->webm=extension==L".webm";
    try { impl_->worker=std::thread([impl=impl_.get(),path] { impl->run(path); }); }
    catch(...) { impl_.reset(); throw; }
}
void VideoRecorder::stop() {
    if(!impl_) return;
    auto impl=std::move(impl_);
    { std::lock_guard<std::mutex> lock(impl->mutex); impl->closing=true; }
    impl->cv.notify_all();
    impl->worker.join();
    if(impl->error[0]) throw std::runtime_error(impl->error.data());
    if(impl->overflow) throw std::runtime_error("Il codificatore non riusciva a tenere il passo. Salvata la parte registrata.");
}
bool VideoRecorder::active() const { return static_cast<bool>(impl_); }
bool VideoRecorder::needsAudio() const { return impl_ && impl_->webm; }
bool VideoRecorder::submit(const std::vector<std::uint32_t>& rgb,const std::vector<std::int16_t>& pcm) {
    if(!impl_) return false;
    auto& p=*impl_;
    const int limit=p.webm?6000:1000;
    const int number=p.submitted++;
    if(number>=limit) return true;
    if(rgb.size()!=std::size_t(W*inputH)) throw std::runtime_error("Fotogramma di dimensioni errate.");
    {
        std::lock_guard<std::mutex> lock(p.mutex);
        if(p.error[0] || p.overflow) return true;
        if(p.webm || number%5==0) {
            if(p.queue.size()>=24) { p.overflow=true; return true; }
            p.queue.push_back({number,rgb,p.webm?pcm:std::vector<std::int16_t>{}});
        }
    }
    p.cv.notify_one();
    return p.submitted>=limit;
}
}

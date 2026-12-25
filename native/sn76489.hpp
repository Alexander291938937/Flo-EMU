#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>

namespace flo {
// SN76489AN expansion: 3.576 MHz oscillator / 16; CPU at 1 MHz.
// Independent digital model, mono output; no analogue board filter or READY timing.
struct Sn76489 {
    int address{}; // low address byte: 0 (absent), 0xFE or 0xFF
    bool started{};
    int phase{}, latched{}, noise{}, lfsr{0x10000};
    std::array<int,3> tone{}, counter{1,1,1};
    std::array<int,3> polarity{};
    std::array<int,4> attenuation{15,15,15,15};
    int noiseCounter{1};
    static constexpr int clockHz=3576000;
    static constexpr std::array<double,16> gain{
        1,.7943282347,.6309573445,.5011872336,.3981071706,.3162277660,
        .2511886432,.1995262315,.1584893192,.1258925412,.1,.0794328235,
        .0630957344,.0501187234,.0398107171,0
    };
    void select(int a) {
        if(a!=0 && a!=0xfe && a!=0xff) throw std::invalid_argument("SN76489AN address");
        *this=Sn76489{}; address=a;
    }
    void reset(){select(address);}
    int period(int ch) const {return tone[ch]?tone[ch]:1024;}
    int noisePeriod() const {return (noise&3)==3?2*period(2):32<<(noise&3);}
    void write(int a,int v) {
        if(!address||a!=address)return;
        started=true;
        if(v&128) latched=(v>>4)&7;
        if(latched&1) attenuation[latched>>1]=v&15;
        else if(latched==6) {noise=v&7;lfsr=0x10000;}
        else {
            auto& n=tone[latched>>1];
            n=(v&128)?(n&0x3f0)|(v&15):(n&15)|((v&63)<<4);
        }
    }
    void tick() {
        if(!started||!address)return;
        phase+=3576;
        if(phase<16000)return;
        phase-=16000;
        for(int ch=0;ch<3;++ch) if(--counter[ch]<=0){
            counter[ch]=period(ch);polarity[ch]^=1;
        }
        if(--noiseCounter<=0){
            noiseCounter=noisePeriod();
            const int feedback=((lfsr>>2)&1)^((noise&4)?((lfsr>>3)&1):0);
            lfsr=(lfsr>>1)|(feedback<<16);
        }
    }
    double level() const {
        if(!started||!address)return 0;
        double out=0;
        for(int ch=0;ch<3;++ch)if(polarity[ch])out+=gain[attenuation[ch]];
        if(lfsr&1)out+=gain[attenuation[3]];
        return .20*out;
    }
    // Optional extension in existing reserved state header. All-zero when absent,
    // preserving byte-for-byte older state checksums and safe legacy reads.
    static constexpr int stateOffset=900, stateBytes=32;
    void save(std::uint8_t* dst) const {
        for(int i=0;i<stateBytes;++i)dst[i]=0;
        if(!address)return;
        dst[0]='P';dst[1]='S';dst[2]='G';dst[3]=1;dst[4]=address;dst[5]=started;
        dst[6]=latched;dst[7]=noise;
        auto put=[&](int p,int n){dst[p]=n&255;dst[p+1]=(n>>8)&255;};
        put(8,phase);put(10,lfsr);dst[12]=(lfsr>>16)&1;
        put(13,noiseCounter);
        for(int i=0;i<3;++i){put(15+2*i,tone[i]);put(21+2*i,counter[i]);dst[27]|=polarity[i]<<i;}
        for(int i=0;i<4;++i)dst[28+i]=attenuation[i];
    }
    void load(const std::uint8_t* src) {
        bool empty=true;for(int i=0;i<stateBytes;++i)empty&=src[i]==0;
        if(empty){select(0);return;}
        auto get=[&](int p){return int(src[p])+(int(src[p+1])<<8);};
        auto invalid=[](){throw std::runtime_error("Stato SN76489AN non valido.");};
        if(src[0]!='P'||src[1]!='S'||src[2]!='G'||src[3]!=1||
           (src[4]!=254&&src[4]!=255)||src[5]>1||src[6]>7||src[7]>7||
           get(8)>=16000||src[12]>1||get(13)<1||get(13)>2048||src[27]>7)invalid();
        Sn76489 n;n.address=src[4];n.started=src[5];n.latched=src[6];n.noise=src[7];
        n.phase=get(8);n.lfsr=get(10)+(int(src[12])<<16);n.noiseCounter=get(13);
        if(!n.lfsr)invalid();
        for(int i=0;i<3;++i){
            n.tone[i]=get(15+2*i);n.counter[i]=get(21+2*i);n.polarity[i]=(src[27]>>i)&1;
            if(n.tone[i]>1023||n.counter[i]<1||n.counter[i]>1024)invalid();
        }
        for(int i=0;i<4;++i){if(src[28+i]>15)invalid();n.attenuation[i]=src[28+i];}
        *this=n;
    }
};
}

// PC128S/PC128E compatibility with Flo-EMU v0.3.1.
#include "state.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

namespace flo {
namespace {
constexpr int iterations = 600000;
constexpr std::size_t saltSize = 16, nonceSize = 12, tagSize = 16, cryptoHeader = 35;
constexpr std::uint64_t preciseInteger = (1ULL << 53) - 1;
using Digest = std::array<std::uint8_t,32>;
[[noreturn]] void error(const char* message) { throw std::runtime_error(message); }
bool starts(const Bytes& data, std::string_view prefix) {
    return data.size() >= prefix.size() && std::equal(prefix.begin(),prefix.end(),data.begin());
}

#ifdef _WIN32
void check(NTSTATUS status) {
    if (status < 0) error("Errore nella libreria crittografica di Windows.");
}
PUCHAR mutableBytes(const std::uint8_t* p) { return const_cast<PUCHAR>(p); }
struct Provider {
    BCRYPT_ALG_HANDLE handle{};
    explicit Provider(LPCWSTR algorithm, ULONG flags=0) {
        check(BCryptOpenAlgorithmProvider(&handle,algorithm,nullptr,flags));
    }
    ~Provider() { BCryptCloseAlgorithmProvider(handle,0); }
    Provider(const Provider&)=delete;
    Provider& operator=(const Provider&)=delete;
    ULONG property(LPCWSTR prop) const {
        ULONG value{},got{};
        check(BCryptGetProperty(handle,prop,reinterpret_cast<PUCHAR>(&value),sizeof value,&got,0));
        return value;
    }
};
struct HashHandle { BCRYPT_HASH_HANDLE handle{}; ~HashHandle() { if (handle) BCryptDestroyHash(handle); } };
struct KeyHandle { BCRYPT_KEY_HANDLE handle{}; ~KeyHandle() { if (handle) BCryptDestroyKey(handle); } };
Digest sha(const std::uint8_t* p,std::size_t length) {
    static const Provider provider(BCRYPT_SHA256_ALGORITHM);
    Bytes buffer(provider.property(BCRYPT_OBJECT_LENGTH));
    HashHandle result;
    check(BCryptCreateHash(provider.handle,&result.handle,buffer.data(),static_cast<ULONG>(buffer.size()),nullptr,0,0));
    check(BCryptHashData(result.handle,mutableBytes(p),static_cast<ULONG>(length),0));
    Digest sum{};
    check(BCryptFinishHash(result.handle,sum.data(),static_cast<ULONG>(sum.size()),0));
    return sum;
}
void randomBytes(std::uint8_t* p,std::size_t n) {
    check(BCryptGenRandom(nullptr,p,static_cast<ULONG>(n),BCRYPT_USE_SYSTEM_PREFERRED_RNG));
}
void eraseKey(Digest& key) { SecureZeroMemory(key.data(),key.size()); }
void derive(Digest& out,std::string_view password,const std::uint8_t* salt) {
    static const Provider provider(BCRYPT_SHA256_ALGORITHM,BCRYPT_ALG_HANDLE_HMAC_FLAG);
    auto* pass = reinterpret_cast<const std::uint8_t*>(password.data());
    check(BCryptDeriveKeyPBKDF2(provider.handle,mutableBytes(pass),static_cast<ULONG>(password.size()),
        mutableBytes(salt),saltSize,iterations,out.data(),static_cast<ULONG>(out.size()),0));
}
void cipher(bool encrypt,const Digest& key,const Bytes& header,const std::uint8_t* input,
            std::size_t length,std::uint8_t* output,std::uint8_t* tag) {
    Provider provider(BCRYPT_AES_ALGORITHM);
    auto* mode=const_cast<PUCHAR>(reinterpret_cast<const UCHAR*>(BCRYPT_CHAIN_MODE_GCM));
    check(BCryptSetProperty(provider.handle,BCRYPT_CHAINING_MODE,mode,sizeof(BCRYPT_CHAIN_MODE_GCM),0));
    Bytes buffer(provider.property(BCRYPT_OBJECT_LENGTH));
    KeyHandle handle;
    check(BCryptGenerateSymmetricKey(provider.handle,&handle.handle,buffer.data(),static_cast<ULONG>(buffer.size()),
                                    mutableBytes(key.data()),static_cast<ULONG>(key.size()),0));
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce=mutableBytes(header.data()+23); info.cbNonce=nonceSize;
    info.pbAuthData=mutableBytes(header.data()); info.cbAuthData=cryptoHeader;
    info.pbTag=tag; info.cbTag=tagSize;
    ULONG got{};
    const auto fn=encrypt ? BCryptEncrypt : BCryptDecrypt;
    const auto status=fn(handle.handle,mutableBytes(input),static_cast<ULONG>(length),&info,nullptr,0,
                         output,static_cast<ULONG>(length),&got,0);
    if (!encrypt && status<0) error("Password errata o file danneggiato.");
    check(status);
    if (got!=length) error("Lunghezza cifrata non valida.");
}
#else
void check(int status) { if (status!=1) error("Errore nella libreria crittografica."); }
Digest sha(const std::uint8_t* p,std::size_t length) {
    Digest out{};
    unsigned size{};
    check(EVP_Digest(p,length,out.data(),&size,EVP_sha256(),nullptr));
    return out;
}
void randomBytes(std::uint8_t* p,std::size_t n) { check(RAND_bytes(p,static_cast<int>(n))); }
void eraseKey(Digest& key) { OPENSSL_cleanse(key.data(),key.size()); }
void derive(Digest& out,std::string_view password,const std::uint8_t* salt) {
    check(PKCS5_PBKDF2_HMAC(password.data(),static_cast<int>(password.size()),salt,saltSize,
                           iterations,EVP_sha256(),static_cast<int>(out.size()),out.data()));
}
void cipher(bool encrypt,const Digest& key,const Bytes& header,const std::uint8_t* input,
            std::size_t length,std::uint8_t* output,std::uint8_t* tag) {
    std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    if (!ctx) error("Memoria insufficiente.");
    auto* p=ctx.get();
    check(EVP_CipherInit_ex(p,EVP_aes_256_gcm(),nullptr,key.data(),header.data()+23,encrypt));
    int n{},tail{};
    check(EVP_CipherUpdate(p,nullptr,&n,header.data(),cryptoHeader));
    check(EVP_CipherUpdate(p,output,&n,input,static_cast<int>(length)));
    if (!encrypt) check(EVP_CIPHER_CTX_ctrl(p,EVP_CTRL_GCM_SET_TAG,tagSize,tag));
    if (EVP_CipherFinal_ex(p,output+n,&tail)!=1) error("Password errata o file danneggiato.");
    if (static_cast<std::size_t>(n+tail)!=length) error("Lunghezza cifrata non valida.");
    if (encrypt) check(EVP_CIPHER_CTX_ctrl(p,EVP_CTRL_GCM_GET_TAG,tagSize,tag));
}
#endif

struct Secret { Digest key{}; ~Secret() { eraseKey(key); } };
Bytes crypt(const Bytes& input,std::string_view password,bool encrypt) {
    if (password.empty()) error("Questo stato richiede una password.");
    if (password.size()>4096) error("Password troppo lunga.");
    Bytes header;
    if (encrypt) {
        header={'P','C','1','2','8','E',1};
        header.resize(cryptoHeader);
        randomBytes(header.data()+7, saltSize+nonceSize);
    } else {
        if (input.size()<cryptoHeader+tagSize || input[6]!=1) error("Intestazione cifrata non valida.");
        header.assign(input.begin(),input.begin()+cryptoHeader);
    }
    Secret secret;
    derive(secret.key,password,header.data()+7);
    if (encrypt) {
        Bytes output=header;
        output.resize(cryptoHeader+input.size()+tagSize);
        cipher(true,secret.key,header,input.data(),input.size(),output.data()+cryptoHeader,
               output.data()+cryptoHeader+input.size());
        return output;
    }
    const auto length=input.size()-cryptoHeader-tagSize;
    Bytes output(length);
    std::array<std::uint8_t,tagSize> tag{};
    std::copy_n(input.end()-tagSize,tagSize,tag.begin());
    cipher(false,secret.key,header,input.data()+cryptoHeader,length,output.data(),tag.data());
    return output;
}
std::string hashText(const std::uint8_t* p,std::size_t size) {
    const auto sum=sha(p,size);
    constexpr char hex[]="0123456789abcdef";
    std::string result;
    result.reserve(64);
    for (unsigned v:sum) { result+=hex[v>>4]; result+=hex[v&15]; }
    return result;
}
std::string hashText(const Bytes& b) { return hashText(b.data(),b.size()); }
std::string identity(const Bus& b) {
    if (b.disk && b.disk->dirty) error("Esporta e rimonta il floppy modificato.");
    const auto firmware=b.firmware.empty()?"ram":hashText(b.firmware);
    const auto tape=b.tapeData.empty()?std::string{}:hashText(b.tapeData);
    std::string name=b.firmware.empty()?"demo."+std::to_string(b.demoMode):firmware;
    if (b.directTape && !tape.empty()) name="bin."+firmware+"."+tape;
    else if (b.cartridge) {
        const auto& c=*b.cartridge;
        const auto kind=c.kind==CartKind::standard?"cart":c.kind==CartKind::flash?"flash":"cpu";
        name+="."+std::string(kind)+"."+hashText(c.data.data(),c.originalSize);
    }
    name+="."+tape;
    if (b.disk) name+="."+hashText(b.disk->data);
    if (name.size()>255) name="sha256:"+hashText(reinterpret_cast<const std::uint8_t*>(name.data()),name.size());
    return name;
}

class Fields {
    std::uint8_t* data;
    std::size_t pos{};
    bool reading;
public:
    Fields(std::uint8_t* data,bool reading): data(data),reading(reading) {}
    double floating(double value) {
        static_assert(sizeof(double)==8 && std::numeric_limits<double>::is_iec559);
        std::uint64_t bits{};
        if (reading) {
            for (unsigned i=0;i<8;i++) bits|=std::uint64_t(data[pos+i])<<(i*8);
            std::memcpy(&value,&bits,8);
        } else {
            std::memcpy(&bits,&value,8);
            for (unsigned i=0;i<8;i++) data[pos+i]=static_cast<std::uint8_t>(bits>>(i*8));
        }
        pos+=8;
        return value;
    }
    double number(double value,double limit=255,double minimum=0) {
        value=floating(value);
        if (!(value>=minimum && value<=limit) || value!=std::trunc(value))
            error("Campo numerico .state non valido.");
        return value;
    }
    template<class T> void num(T& value,double max=255) {
        value=static_cast<T>(number(static_cast<double>(value),max));
    }
    template<class T,std::size_t N> void raw(std::array<T,N>& array) {
        for (auto& v:array) {
            if (reading) v=data[pos];
            else data[pos]=static_cast<std::uint8_t>(v);
            ++pos;
        }
    }
};

void transfer(Bus& b,Cpu& c,std::uint8_t* data,bool reading) {
    Fields f(data,reading);
    f.num(c.a); f.num(c.b); f.num(c.cc); f.num(c.dp);
    f.num(c.x,65535); f.num(c.y,65535); f.num(c.s,65535); f.num(c.u,65535); f.num(c.pc,65535);
    f.num(c.irq,1); f.num(c.firq,1); f.num(c.nmiLine,1); f.num(c.pendingNmi,1); f.num(c.armed,1);
    c.wait=static_cast<Cpu::Wait>(static_cast<int>(f.number(static_cast<int>(c.wait),2)));
    f.num(b.cycles,preciseInteger); f.num(b.legacy); f.num(b.directions); f.num(b.buttons);
    f.number(0,1); f.num(b.signal,1);
    for (auto& p:b.ports) {
        f.num(p.ddr); f.num(p.latch); f.num(p.pending); f.num(p.control,63);
        f.number(0,1); f.number(0,1); f.number(1,1);
    }
    f.num(b.sys1); f.num(b.sys2); f.num(b.page); f.num(b.cart); f.num(b.mode);
    f.number(0); f.num(b.index,31); f.num(b.phase,19967);
    f.number(0,63999); f.num(b.pen,1); f.number(0,1);
    f.raw(b.palette);
    for (std::size_t i=0;i<b.palette.size();i+=2)
        f.number(b.palette[i]+256*(b.palette[i+1]&15),4095);
    f.raw(b.keys);
    if (b.cartridge) f.num(b.cartridge->bank,b.cartridge->banks-1);
    f.num(b.frames,preciseInteger); f.number(-1,19967,-1); f.number(0,319); f.number(0,199);
    f.num(b.position,static_cast<double>(b.wave.size()*833ULL/2+2));
    f.num(b.playing,1);
    const double phase=f.floating(b.audio.samplePhase);
    const double total=f.floating(0);
    const double low=f.floating(0);
    const double dc=f.floating(b.audio.dc);
    for (double value:{phase,total,low,dc}) {
        if (!std::isfinite(value) || std::abs(value)>3000000) error("Stato audio non valido.");
    }
    if (reading) {
        b.audio.samplePhase=static_cast<int>(std::fmod(std::max(0.,phase),1000000.));
        b.audio.dc=dc;
        b.audio.pcm.clear();
    }
    if(reading)b.psg.load(data+Sn76489::stateOffset);
    else b.psg.save(data+Sn76489::stateOffset);
    if (reading) std::copy_n(data+1024,b.ram.size(),b.ram.begin());
    else std::copy(b.ram.begin(),b.ram.end(),data+1024);
}

void copyCpu(Cpu& dst,const Cpu& src) {
    dst.a=src.a; dst.b=src.b; dst.cc=src.cc; dst.dp=src.dp;
    dst.x=src.x; dst.y=src.y; dst.s=src.s; dst.u=src.u; dst.pc=src.pc;
    dst.irq=src.irq; dst.firq=src.firq; dst.nmiLine=src.nmiLine;
    dst.pendingNmi=src.pendingNmi; dst.armed=src.armed; dst.wait=src.wait;
    dst.start=src.start; dst.code=src.code; dst.strictIllegal=src.strictIllegal;
}
}

Bytes encodeState(const Machine& m,std::string_view password) {
    if (m.bus.tapeRecorder) error("Ferma la registrazione.");
    // At least eight Unicode code points, as in the Python API, when encrypting.
    if (!password.empty() && std::count_if(password.begin(),password.end(),
        [](unsigned char ch){return (ch&0xc0)!=0x80;})<8) error("Usa almeno 8 caratteri.");
    const auto name=identity(m.bus);
    Bytes result={'P','C','1','2','8','S',1,static_cast<std::uint8_t>(name.size())};
    result.insert(result.end(),name.begin(),name.end());
    const auto offset=result.size();
    result.resize(offset+stateBodySize);
    auto copy=std::make_unique<Bus>(m.bus);
    Cpu cpu=m.cpu;
    transfer(*copy,cpu,result.data()+offset,false);
    std::vector<std::uint32_t> pixels(640*200);
    m.render(pixels.data());
    constexpr int width=704,height=220;
    auto* preview=result.data()+offset+1024+131072;
    for (int i=0;i<width*height;++i) preview[i*4+3]=255;
    for (int y=0;y<200;++y) for (int x=0;x<640;++x) {
        const auto color=pixels[y*640+x];
        auto* dst=preview+((y+10)*width+x+32)*4;
        dst[0]=static_cast<std::uint8_t>(color>>16);
        dst[1]=static_cast<std::uint8_t>(color>>8);
        dst[2]=static_cast<std::uint8_t>(color);
    }
    std::copy_n(preview,width*height*4,preview+width*height*4);
    const auto checksum=sha(result.data(),result.size());
    result.insert(result.end(),checksum.begin(),checksum.end());
    if (!m.bus.tapeData.empty()) {
        result[6]=2;
        result.insert(result.end(),m.bus.tapeData.begin(),m.bus.tapeData.end());
    }
    return password.empty()?result:crypt(result,password,true);
}

void decodeState(Machine& m,const Bytes& saved,std::string_view password) {
    if (m.bus.tapeRecorder) error("Ferma la registrazione.");
    if (m.bus.disk && m.bus.disk->dirty) error("Esporta e rimonta il floppy modificato.");
    if (saved.size()>stateMaxSize) error("Stato troppo grande.");
    Bytes data=starts(saved,"PC128E")?crypt(saved,password,false):saved;
    if (data.size()<8 || !starts(data,"PC128S") || (data[6]!=1 && data[6]!=2))
        error("Formato .state non riconosciuto.");
    const unsigned version=data[6];
    const std::size_t offset=8+data[7], end=offset+stateBodySize;
    if (data.size()<end+32) error("File .state incompleto.");
    const auto tapeSize=data.size()-(end+32);
    if ((tapeSize!=0)!=(version==2) || tapeSize>1000000) error("Nastro dello stato non valido.");
    data[6]=1;
    const auto checksum=sha(data.data(),end);
    if (!std::equal(checksum.begin(),checksum.end(),data.begin()+end)) error("Checksum .state errato.");
    const std::string name(data.begin()+8,data.begin()+offset);
    auto next=std::make_unique<Machine>();
    next->bus=Bus{};
    next->bus.firmware=m.bus.firmware;
    next->bus.model=m.bus.model;
    next->bus.cartridge=m.bus.cartridge;
    next->bus.disk=m.bus.disk;
    next->bus.demoMode=m.bus.demoMode;
    next->bus.audio.enabled=m.bus.audio.enabled;
    next->bus.audio.volume=m.bus.audio.volume;
    next->bus.audio.tapeLevel=m.bus.audio.tapeLevel;
    if (tapeSize) next->loadTape(Bytes(data.begin()+end+32,data.end()),false);
    else { next->bus.tapeData=m.bus.tapeData; next->bus.wave=m.bus.wave; }
    next->bus.directTape=name.compare(0,4,"bin.")==0 && !next->bus.tapeData.empty();
    if (next->bus.firmware.empty() && name.compare(0,5,"demo.")==0) {
        bool valid=false;
        for (auto mode:{0,33,36,37,38,42,123}) {
            if (name.compare(0,std::to_string(mode).size()+6,"demo."+std::to_string(mode)+".")==0) {
                next->bus.demoMode=mode; valid=true; break;
            }
        }
        if (!valid) error("Modo demo non valido.");
    }
    if (identity(next->bus)!=name) error("Scegli la stessa ROM, cartuccia e disco dello stato.");
    next->cpu.powerOn();
    transfer(next->bus,next->cpu,data.data()+offset,true);
    m.bus=std::move(next->bus);
    copyCpu(m.cpu,next->cpu);
}
}

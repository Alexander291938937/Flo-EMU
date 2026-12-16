#include "state.hpp"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
flo::Bytes hex(std::string_view text) {
    auto digit=[](char c){ return c>='a'?c-'a'+10:c-'0'; };
    flo::Bytes bytes;
    for (std::size_t n=0;n<text.size();n+=2)
        bytes.push_back(static_cast<std::uint8_t>(16*digit(text[n])+digit(text[n+1])));
    return bytes;
}
void mount(flo::Machine& m) {
    flo::Bytes data(100);
    for (unsigned i=0;i<data.size();++i) data[i]=static_cast<std::uint8_t>(i);
    m.bus.cartridge.emplace(std::move(data),flo::CartKind::standard);
}
void checkHeader(const flo::Bytes& data,unsigned version,std::string_view checksum) {
    require(data.size()>8 && std::string_view(reinterpret_cast<const char*>(data.data()),6)=="PC128S",
        "Invalid state header");
    require(data[6]==version,"Unexpected PC128S version");
    const auto offset=8+data[7]+flo::stateBodySize;
    const auto hash=hex(checksum);
    require(data.size()>=offset+hash.size() && std::equal(hash.begin(),hash.end(),data.begin()+offset),
        "State bytes differ from the v0.3.1 golden checksum");
}
void reject(flo::Machine& m,const flo::Bytes& state,std::string_view password={},std::string_view reason={}) {
    const auto before=flo::encodeState(m);
    try { flo::decodeState(m,state,password); }
    catch (const std::runtime_error& e) {
        require(reason.empty() || std::string_view(e.what()).find(reason)!=std::string_view::npos,
            "Unexpected state error");
        require(flo::encodeState(m)==before,"Failed import mutated the destination machine");
        return;
    }
    throw std::runtime_error("Invalid state was accepted");
}
}
int main() try {
    constexpr std::string_view pass="demo-pass-123";
    const flo::Bytes k7={1,1,0x3c,0x5a,1,4,1,2,253};
    auto source=std::make_unique<flo::Machine>();
    auto target=std::make_unique<flo::Machine>();
    mount(*source); mount(*target);
    // The full payload checksums below come from tag v0.3.1:
    // mount bytes 0..99 on the freshly started demo; for v2 additionally
    // mount k7, start playback, advance a frame and set sound.phase=464000,
    // sound.dc=0.5. Fixed exact audio values avoid compiler FP variance.
    const auto v1=flo::encodeState(*source);
    checkHeader(v1,1,"c5a42278cad05c828b07fca3f720bfee2a9546ded154dd1d4bdcfa2d518b8221");
    flo::decodeState(*target,v1);
    require(flo::encodeState(*target)==v1,"PC128S v1 roundtrip failed");

    source->loadTape(k7,false);
    source->bus.playing=true;
    source->runFrame();
    source->bus.audio.samplePhase=464000;
    source->bus.audio.dc=0.5;
    const auto v2=flo::encodeState(*source);
    checkHeader(v2,2,"1153b37e8ade48b31a5a2576988012bbb24540bf266161aca17a0b735011a8fa");
    flo::decodeState(*target,v2);
    require(target->bus.tapeData==k7 && target->bus.playing &&
            target->bus.position==source->bus.position,"Tape state was not restored");
    require(target->bus.audio.samplePhase==464000 && target->bus.audio.dc==0.5,"Sound state was not restored");
    require(flo::encodeState(*target)==v2,"PC128S v2 roundtrip failed");

    auto bad=v2;
    bad[10000]^=0x20;
    reject(*target,bad,{},"Checksum");
    bad.resize(20);
    reject(*target,bad,{},"incompleto");
    auto wrongCart=std::make_unique<flo::Machine>();
    reject(*wrongCart,v2,{},"stessa ROM");

    const auto encrypted=flo::encodeState(*source,pass);
    require(encrypted.size()==v2.size()+51 &&
            std::string_view(reinterpret_cast<const char*>(encrypted.data()),7)=="PC128E\x01",
            "Invalid PC128E format");
    auto encryptedTarget=std::make_unique<flo::Machine>();
    mount(*encryptedTarget);
    flo::decodeState(*encryptedTarget,encrypted,pass);
    require(flo::encodeState(*encryptedTarget)==v2,"Encrypted state roundtrip failed");
    reject(*encryptedTarget,encrypted,"not-the-right-password","Password errata");
    reject(*encryptedTarget,encrypted,{},"richiede una password");
    bad=encrypted;
    bad.back()^=0x20;
    reject(*encryptedTarget,bad,pass,"Password errata");

    // v0.3.1 AES-GCM oracle: salt bytes 0..15, nonce bytes 16..27,
    // pass above, and a deliberately incomplete PC128S payload. The error
    // must come from the plaintext parser, not authentication.
    const auto oracle=hex("50433132384501000102030405060708090a0b0c0d0e0f101112131415161718191a1b"
                         "dfedafd61bc1b06ffb39a5a4559ef8bc9dc0eae39ff18310");
    reject(*encryptedTarget,oracle,pass,"incompleto");
    std::cout << "PC128S v1/v2 golden checksums and PC128E authentication verified\n";
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }

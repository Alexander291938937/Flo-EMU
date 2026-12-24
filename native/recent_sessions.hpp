#pragma once
#include "machine.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace flo {
// The history contains only a bounded thumbnail of the emulated framebuffer,
// identifying metadata, and the original paths of explicitly opened firmware.
constexpr unsigned recentLimit=6, recentTotalLimit=2*recentLimit, recentWidth=160, recentHeight=100;
constexpr std::size_t recentFileLimit=1024*1024;
enum class RecentKind : std::uint8_t { embedded, external, demo, diagnostic };
enum class RecentTapeMode : std::uint8_t { none, mounted, direct, sequential };
struct RecentTape {
    RecentTapeMode mode{RecentTapeMode::none};
    std::filesystem::path path;
    std::string hash;
};

struct RecentSession {
    RecentKind kind{RecentKind::demo};
    Model model{Model::pc128};
    bool open{}, experimental{};
    int demoMode{123};
    std::uint64_t opened{};
    std::string hash;
    std::vector<std::filesystem::path> paths;
    std::vector<std::uint32_t> thumbnail;
    RecentTape tape;
};
inline bool isTapeRecent(const RecentSession& e) {return e.tape.mode!=RecentTapeMode::none;}
inline bool sameRecent(const RecentSession& a,const RecentSession& b) {
    if(isTapeRecent(a)!=isTapeRecent(b))return false;
    if(isTapeRecent(a)&&a.tape.hash!=b.tape.hash)return false;
    if(a.kind==RecentKind::demo || b.kind==RecentKind::demo)
        return a.kind==b.kind;
    if(a.kind==RecentKind::diagnostic || b.kind==RecentKind::diagnostic)
        return a.kind==b.kind;
    return a.model==b.model && a.hash==b.hash;
}
inline bool recentHashValid(const std::string& hash) {
    return hash.size()==64 && std::all_of(hash.begin(),hash.end(),[](char c){
        return (c>='0'&&c<='9')||(c>='a'&&c<='f');
    });
}
inline std::vector<std::uint32_t> recentThumbnail(Machine& machine,PaletteProfile profile) {
    std::vector<std::uint32_t> raster(screenWidth*screenRows);
    std::vector<std::uint32_t> thumb(recentWidth*recentHeight);
    machine.render(raster.data(),profile);
    for(unsigned y=0;y<recentHeight;++y) for(unsigned x=0;x<recentWidth;++x)
        thumb[y*recentWidth+x]=raster[y*screenRows/recentHeight*screenWidth+x*screenWidth/recentWidth]&0xffffff;
    return thumb;
}
inline void upsertRecent(std::vector<RecentSession>& entries,RecentSession item) {
    if(std::any_of(entries.begin(),entries.end(),[&](const auto& e){
        return sameRecent(e,item) && e.opened>item.opened;
    }))return;
    entries.erase(std::remove_if(entries.begin(),entries.end(),[&](const auto& e){
        return sameRecent(e,item);
    }),entries.end());
    entries.push_back(std::move(item));
    std::stable_sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.opened>b.opened;});
    unsigned firmware=0,tapes=0;
    entries.erase(std::remove_if(entries.begin(),entries.end(),[&](const auto& e){
        return ++(isTapeRecent(e)?tapes:firmware)>recentLimit;
    }),entries.end());
}
inline bool validRecentPath(const std::filesystem::path& path) {
    const auto text=path.u8string();
    return path.is_absolute() && !text.empty() && text.size()<=8192 && text.find('\0')==std::string::npos;
}
inline bool validRecent(const RecentSession& e) {
    if(static_cast<unsigned>(e.kind)>3 || static_cast<unsigned>(e.model)>2 ||
       !e.opened || e.thumbnail.size()!=recentWidth*recentHeight ||
       static_cast<unsigned>(e.tape.mode)>3) return false;
    if(isTapeRecent(e)) {
        if(!recentHashValid(e.tape.hash)||!validRecentPath(e.tape.path))return false;
    } else if(!e.tape.hash.empty()||!e.tape.path.empty())return false;
    if(e.kind==RecentKind::demo) {
        const int mode=e.demoMode;
        return e.hash.empty() && e.paths.empty() && !e.open && !e.experimental &&
            (mode==0||mode==33||mode==36||mode==37||mode==38||mode==42||mode==123);
    }
    if(!recentHashValid(e.hash)) return false;
    if(e.kind==RecentKind::embedded) return e.paths.empty() && !e.experimental && e.open && e.model==Model::pc128;
    if(e.kind==RecentKind::diagnostic) return e.paths.empty() && !e.experimental && !e.open && e.model==Model::pc128;
    if(e.paths.empty()||e.paths.size()>2) return false;
    for(const auto& path:e.paths) {
        const auto text=path.u8string();
        if(!path.is_absolute() || text.empty() || text.size()>8192 ||
           text.find('\0')!=std::string::npos) return false;
    }
    return true;
}
inline Bytes encodeRecents(const std::vector<RecentSession>& entries) {
    if(entries.size()>recentTotalLimit) throw std::runtime_error("Cronologia troppo grande.");
    const auto tapes=std::count_if(entries.begin(),entries.end(),isTapeRecent);
    if(tapes>recentLimit||entries.size()-tapes>recentLimit)throw std::runtime_error("Cronologia troppo grande.");
    Bytes out={'F','L','R','2',static_cast<std::uint8_t>(entries.size())};
    auto number=[&](std::uint64_t n,unsigned count) {
        for(unsigned i=0;i<count;++i) out.push_back(static_cast<std::uint8_t>(n>>(i*8)));
    };
    auto string=[&](const std::string& s) {
        number(s.size(),4); out.insert(out.end(),s.begin(),s.end());
    };
    for(const auto& e:entries) {
        if(!validRecent(e)) throw std::runtime_error("Voce recente non valida.");
        number(static_cast<unsigned>(e.kind),1); number(static_cast<unsigned>(e.model),1);
        number((e.open?1u:0u)|(e.experimental?2u:0u),1); number(e.demoMode,1);
        number(e.opened,8); string(e.hash); number(e.paths.size(),1);
        for(const auto& path:e.paths) string(path.u8string());
        number(static_cast<unsigned>(e.tape.mode),1);
        if(isTapeRecent(e)){string(e.tape.path.u8string());string(e.tape.hash);}
        // Small RGB thumbnails, no desktop image and no firmware payload.
        for(auto rgb:e.thumbnail) number(rgb&0xffffff,3);
    }
    if(out.size()>recentFileLimit) throw std::runtime_error("Cronologia troppo grande.");
    return out;
}
inline std::vector<RecentSession> decodeRecents(const Bytes& data) {
    if(data.size()<5 || data.size()>recentFileLimit ||
       data[0]!='F' || data[1]!='L' || data[2]!='R' || (data[3]!='1'&&data[3]!='2') ||
       data[4]>(data[3]=='1'?recentLimit:recentTotalLimit))
        throw std::runtime_error("Cronologia non riconosciuta.");
    const bool version2=data[3]=='2';
    std::size_t pos=5;
    auto number=[&](unsigned count) {
        if(count>data.size()-pos) throw std::runtime_error("Cronologia incompleta.");
        std::uint64_t n=0;
        for(unsigned i=0;i<count;++i) n|=std::uint64_t(data[pos++])<<(i*8);
        return n;
    };
    auto string=[&](std::size_t limit) {
        const auto n=number(4);
        if(n>limit||n>data.size()-pos) throw std::runtime_error("Cronologia non valida.");
        std::string s(data.begin()+pos,data.begin()+pos+std::size_t(n)); pos+=std::size_t(n);
        if(s.find('\0')!=std::string::npos) throw std::runtime_error("Cronologia non valida.");
        return s;
    };
    std::vector<RecentSession> entries;
    for(unsigned i=0;i<data[4];++i) {
        RecentSession e;
        e.kind=static_cast<RecentKind>(number(1));e.model=static_cast<Model>(number(1));
        const auto flags=number(1);
        if(flags>3) throw std::runtime_error("Cronologia non valida.");
        e.open=flags&1;e.experimental=flags&2;e.demoMode=int(number(1));e.opened=number(8);
        e.hash=string(64);
        const auto paths=number(1);
        if(paths>2) throw std::runtime_error("Cronologia non valida.");
        for(unsigned n=0;n<paths;++n) e.paths.push_back(std::filesystem::u8path(string(8192)));
        if(version2) {
            e.tape.mode=static_cast<RecentTapeMode>(number(1));
            if(isTapeRecent(e)){e.tape.path=std::filesystem::u8path(string(8192));e.tape.hash=string(64);}
        }
        e.thumbnail.resize(recentWidth*recentHeight);
        for(auto& rgb:e.thumbnail) rgb=static_cast<std::uint32_t>(number(3));
        if(!validRecent(e)) throw std::runtime_error("Cronologia non valida.");
        if(std::any_of(entries.begin(),entries.end(),[&](auto& old){return sameRecent(old,e);}))
            throw std::runtime_error("Cronologia duplicata.");
        entries.push_back(std::move(e));
    }
    const auto tapes=std::count_if(entries.begin(),entries.end(),isTapeRecent);
    if(pos!=data.size()||tapes>recentLimit||entries.size()-tapes>recentLimit)
        throw std::runtime_error("Cronologia non valida.");
    std::stable_sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.opened>b.opened;});
    return entries;
}
}

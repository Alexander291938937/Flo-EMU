#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using Bytes=std::vector<std::uint8_t>;
struct Span { std::size_t offset,length; };
struct Section { std::uint32_t rva,rawSize,rawStart; };

class Image {
public:
    explicit Image(Bytes bytes): data(std::move(bytes)) {}
    std::set<std::string> imports() {
        if (u16(0)!=0x5a4d) fail("Missing MZ signature");
        const auto pe=std::size_t(u32(0x3c));
        if (u32(pe)!=0x4550) fail("Invalid PE signature");
        bounds(pe,24);
        const auto coff=pe+4, opt=pe+24;
        const auto nSections=u16(coff+2), optSize=u16(coff+16);
        bounds(opt,optSize);
        if (u16(coff)!=0x8664 || optSize<112 || u16(opt)!=0x20b || u16(opt+68)!=2)
            fail("Expected a Windows x64 GUI executable");
        const auto directories=u32(opt+108);
        if (directories>static_cast<unsigned>((optSize-112)/8)) fail("Truncated PE data directories");
        const auto sectionTable=opt+optSize;
        if (!nSections || nSections>96) fail("Invalid number of PE sections");
        bounds(sectionTable,std::size_t(nSections)*40);
        for (std::size_t i=0;i<nSections;++i) {
            const auto off=sectionTable+i*40;
            Section s{u32(off+12),u32(off+16),u32(off+20)};
            if (s.rawSize) {
                bounds(s.rawStart,s.rawSize);
                sections.push_back(s);
            }
        }
        std::set<std::string> result;
        readDirectory(result,opt,directories,1,20,3);
        readDirectory(result,opt,directories,13,32,1);
        if (result.empty()) fail("Missing Windows system imports");
        return result;
    }
private:
    Bytes data;
    std::vector<Section> sections;
    [[noreturn]] static void fail(const char* message) { throw std::runtime_error(message); }
    void bounds(std::size_t off,std::size_t length) const {
        if (off>data.size() || length>data.size()-off) fail("Truncated PE file");
    }
    std::uint16_t u16(std::size_t off) const {
        bounds(off,2);
        return data[off]|(std::uint16_t(data[off+1])<<8);
    }
    std::uint32_t u32(std::size_t off) const {
        bounds(off,4);
        return data[off]|(std::uint32_t(data[off+1])<<8)|(std::uint32_t(data[off+2])<<16)|
               (std::uint32_t(data[off+3])<<24);
    }
    Span raw(std::uint32_t rva) const {
        for (const auto& s:sections) {
            if (rva<s.rva || rva-s.rva>=s.rawSize) continue;
            const auto delta=rva-s.rva;
            return {std::size_t(s.rawStart)+delta,s.rawSize-delta};
        }
        fail("Import points outside file-backed PE sections");
    }
    std::string importName(std::uint32_t rva) const {
        const auto span=raw(rva);
        std::string name;
        for (std::size_t i=0;i<std::min<std::size_t>(span.length,260);++i) {
            const int c=data[span.offset+i];
            if (!c) {
                if (name.size()<5 || name.compare(name.size()-4,4,".dll")!=0)
                    fail("Invalid PE DLL name");
                return name;
            }
            if ((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.') name.push_back(char(c));
            else if (c>='A'&&c<='Z') name.push_back(char(c+'a'-'A'));
            else fail("Unexpected character in PE DLL name");
        }
        fail("Unterminated PE DLL name");
    }
    void readDirectory(std::set<std::string>& result,std::size_t opt,std::uint32_t dirs,
                       unsigned index,unsigned stride,unsigned nameWord) const {
        if (dirs<=index) return;
        const auto off=opt+112+index*8;
        const auto rva=u32(off), size=u32(off+4);
        if (!rva && !size) return;
        if (!rva || size<stride) fail("Invalid PE import directory");
        const auto span=raw(rva);
        if (size>span.length) fail("Import directory extends beyond PE section");
        for (std::size_t i=0;i+stride<=size;i+=stride) {
            const auto descriptor=span.offset+i;
            bool empty=true;
            for (unsigned j=0;j<stride;j+=4) if (u32(descriptor+j)) empty=false;
            if (empty) return;
            if (index==13 && !(u32(descriptor)&1)) fail("Delay import descriptor must use an RVA");
            result.insert(importName(u32(descriptor+4*nameWord)));
        }
        fail("Unterminated PE import directory");
    }
};
Bytes load(const std::filesystem::path& path) {
    constexpr std::size_t limit=64*1024*1024;
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if (!in) throw std::runtime_error("Cannot open executable");
    const auto length=in.tellg();
    if (length<0 || static_cast<std::uint64_t>(length)>limit)
        throw std::runtime_error("Executable exceeds the size limit");
    Bytes out(static_cast<std::size_t>(length));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(out.data()),static_cast<std::streamsize>(out.size())))
        throw std::runtime_error("Cannot read executable");
    return out;
}
bool systemDll(std::string_view name) {
    constexpr std::array<std::string_view,15> windows={
        "advapi32.dll", "bcrypt.dll", "comdlg32.dll", "gdi32.dll", "kernel32.dll",
        "ntdll.dll", "ole32.dll", "oleaut32.dll", "psapi.dll", "shell32.dll",
        "shlwapi.dll", "ucrtbase.dll", "user32.dll", "version.dll", "winmm.dll",
    };
    return std::find(windows.begin(),windows.end(),name)!=windows.end() || name.substr(0,11)=="api-ms-win-";
}
}

int main(int argc,char** argv) try {
    if (argc!=2) {
        std::cerr << "Usage: flo_portable_pe <Windows x64 GUI executable>\n";
        return 2;
    }
    const auto imports=Image(load(argv[1])).imports();
    bool success=true;
    for (const auto& name:imports) if (!systemDll(name)) {
        success=false;
        std::cerr << "Non-system DLL import: " << name << '\n';
    }
    if (!success) return 1;
    std::cout << "Only Windows system DLLs:";
    for (const auto& name:imports) std::cout << ' ' << name;
    std::cout << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}

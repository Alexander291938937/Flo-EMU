#include "bus.hpp"
#include "cpu.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace {
constexpr int blockSize=16, caseCount=1024;
constexpr std::uint64_t offsetBasis=14695981039346656037ULL;
using Case=std::array<int,6>;

// Reference: Flo-EMU v0.3.1 (06f4f0a), Cpu6809.step()/Bus(None). One FNV-1a
// digest per 16 cases, over the input and the resulting registers, CPU flags,
// bus-cycle delta, and the same zlib-compatible CRC-32 of physical RAM used
// in the original differential test. All words are hashed little-endian.
// Groups 0-15: page 0; 16-31: $10; 32-47: $11; 48-63: LDA indexed postbytes.
constexpr std::array<std::uint64_t,caseCount/blockSize> reference={
    0x5b107614ac395c6eULL, 0x5262e77cf70e8afdULL, 0xd3bc3c94d9d918b1ULL, 0x9c2fd378ba74f1eaULL,
    0xbbaa340d786f98c2ULL, 0xcfe4cf9cd10de13dULL, 0xc4f01601fb2800d9ULL, 0x47c73c151ec34158ULL,
    0xaff94bbf84db4721ULL, 0xcd9538e6a987b5f5ULL, 0xcbe39b02a971a81dULL, 0xaa0f96277fe33321ULL,
    0x434ad51b867af82fULL, 0x120926655aa86d48ULL, 0xc5bcea73b752d4a5ULL, 0x6356c71bae183e8cULL,
    0xe849ea6cc0dab35eULL, 0xaba14b628252cc71ULL, 0x98e041d37c98b216ULL, 0xdfc13e18fcff12c4ULL,
    0xd4617f80a67723b7ULL, 0xd464266321a226acULL, 0x5ad3bf9c1af46ce2ULL, 0x13ade193edef5b22ULL,
    0x746021d6a67f41f3ULL, 0xb197db6dfbc7a377ULL, 0x45f0007592620554ULL, 0x5b1003f2eb46a80eULL,
    0x4661c09c60dc5ca1ULL, 0x857ab739529e2ff8ULL, 0x77f4432045102ecdULL, 0x9f897772883df2a1ULL,
    0x85ecf8ee7819e82fULL, 0xaf3b8a745632bd7dULL, 0x9ec1ec9a1b91c35cULL, 0xf9c607f4b40ecb05ULL,
    0xbd46e1d0348c7d2eULL, 0x0c2ba817923a9875ULL, 0xee2eefd27567c566ULL, 0x031bf5ecbd9478d9ULL,
    0xb296f1b9508e3419ULL, 0xcffcc04366122244ULL, 0xe2ae48ab012501cfULL, 0xcc21028374e3d5f9ULL,
    0x26cc7b3f7fe7efeaULL, 0xe8904bb4db9995f4ULL, 0xe8f5cb22cad6c5ddULL, 0x368f4a99ba2c28adULL,
    0x8dfbeea12060517dULL, 0xaaaba47ca27a72b4ULL, 0xbcb39e2bc952d19aULL, 0x35f81ad189519ff5ULL,
    0x284552fbad94f376ULL, 0x42e76a1dac25ae8cULL, 0xcbd986a73adeabbdULL, 0x99fd03ddc0c07b2cULL,
    0xea3cfc454a2c51b4ULL, 0x92606d59c48cb1cbULL, 0xb4b8a1cb3624721fULL, 0x6ae1b5839c3a931eULL,
    0x0776c547087d5493ULL, 0x21b743613e2d9fa0ULL, 0x1fd4562bb3f9f0fcULL, 0x38f7ea93f396cecfULL,
};

std::array<std::uint32_t,256> crcTable() {
    std::array<std::uint32_t,256> table{};
    for (unsigned i=0;i<table.size();++i) {
        auto n=i;
        for (int k=0;k<8;++k) n=(n>>1)^((n&1)?0xedb88320u:0);
        table[i]=n;
    }
    return table;
}
void hashWord(std::uint64_t& hash,std::uint32_t word) {
    for (int bit=0;bit<32;bit+=8) {
        hash^=(word>>bit)&255;
        hash*=1099511628211ULL;
    }
}
int randomByte(std::uint32_t& seed) {
    // xorshift32 rather than a library distribution: the byte stream is
    // identical across compilers and is included in the golden digests.
    seed^=seed<<13;
    seed^=seed>>17;
    seed^=seed<<5;
    return seed&255;
}
std::array<Case,caseCount> testCases() {
    std::array<Case,caseCount> cases{};
    std::uint32_t seed=6809;
    int i=0;
    for (int page:{0,16,17})
        for (int op=0;op<256;++op)
            cases[i++]={page,op,randomByte(seed),randomByte(seed),randomByte(seed),randomByte(seed)};
    for (int post=0;post<256;++post) cases[i++]={0,0xa6,post,0x10,0x01,post};
    return cases;
}
}

int main() {
    const auto table=crcTable();
    const auto cases=testCases();
    flo::Bus bus;
    flo::Cpu cpu(bus);
    std::uint64_t hash=offsetBasis;
    bool ok=true;
    for (int index=0;index<caseCount;++index) {
        const auto& input=cases[index];
        const auto [page,op,p0,p1,p2,seed]=input;
        bus=flo::Bus{};
        cpu.powerOn();
        cpu.pc=0x3000;
        cpu.dp=0x21;
        cpu.x=0x3400; cpu.y=0x3500; cpu.u=0x4600; cpu.s=0x4500;
        cpu.a=(seed*23+17)&255; cpu.b=(seed*39+13)&255; cpu.cc=(seed*37)&255;
        cpu.armed=true;
        int address=0x3000;
        if(page) bus.write(address++,page);
        for (int b:{op,p0,p1,p2}) bus.write(address++,b);
        for (int i=0;i<512;++i) {
            bus.write(0x2100+i,(i*7+seed)&255);
            bus.write(0x4400+i,(i*17+seed)&255);
        }
        const auto before=bus.cycles;
        bool failed=false;
        try { cpu.step(); } catch (const std::runtime_error&) { failed=true; }
        std::uint32_t ram=0xffffffffu;
        for (int v:bus.ram) ram=table[(ram^v)&255]^(ram>>8);
        for (int v:input) hashWord(hash,static_cast<std::uint32_t>(v));
        for (int v:{int(failed),cpu.a,cpu.b,cpu.x,cpu.y,cpu.u,cpu.s,cpu.dp,
                     cpu.pc,cpu.cc,static_cast<int>(cpu.wait),int(cpu.armed)})
            hashWord(hash,static_cast<std::uint32_t>(v));
        hashWord(hash,static_cast<std::uint32_t>(bus.cycles-before));
        hashWord(hash,ram^0xffffffffu);
        if (index%blockSize!=blockSize-1) continue;
        const auto golden=reference[index/blockSize];
        if (golden!=hash) {
            std::cerr << "Divergenza 6809: "
                      << (index<768?"pagina $":"LDA indicizzato, postbyte $") << std::hex;
            if(index<768) std::cerr << page << ", opcode $";
            const int last=index<768?op:p0;
            std::cerr << last-blockSize+1 << "-$" << last
                      << " (atteso " << golden << ", ottenuto " << hash << ")\n";
            ok=false;
        }
        hash=offsetBasis;
    }
    if (!ok) return 1;
    std::cout << caseCount << " casi CPU: registri, RAM e cicli conformi a v0.3.1\n";
}

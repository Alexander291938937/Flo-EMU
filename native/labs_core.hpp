#pragma once
#include "bus.hpp"
#include "cpu.hpp"
#include <string>
#include <vector>

namespace flo::lab {
struct Region { int first,last; const wchar_t* name; const wchar_t* detail; };
struct Register { int address; const wchar_t* name; const wchar_t* read; const wchar_t* write; };
struct Instruction { int address; Bytes bytes; const wchar_t* mnemonic; const wchar_t* note; };
struct Keystroke { int row, column; bool shift; };
extern const Region regions[8];
extern const Register registers[17];
extern const wchar_t* const busNames[5];
extern const wchar_t* const cpuNames[3];
const wchar_t* contact(Model,int row,int column);
std::vector<Keystroke> mapText(Model,std::wstring text);
int physicalRam(int address,int page,int plane);
struct BusLab {
    Bus bus;
    int address{}, value{};
    const wchar_t* guide{};
    std::vector<std::wstring> history;
    void prepare(int lesson);
    int action(int kind,int addr,int data=0);
};
struct CpuLab {
    Bus bus;
    Cpu cpu{bus};
    std::vector<Instruction> lines;
    int lesson{};
    void load(int);
    void run(int count);
};
bool verifyLabs();
}

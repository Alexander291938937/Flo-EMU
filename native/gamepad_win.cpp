#include "gamepad.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <xinput.h>
#include <cstring>

namespace flo {
namespace {
constexpr ULONGLONG reconnectDelay=1000; // No per-frame polling of empty slots.

PadInput decodeXInput(const XINPUT_GAMEPAD& pad) noexcept {
    PadInput p{true,pad.sThumbLX,pad.sThumbLY};
    constexpr WORD flags[]={
        XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,
        XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,
        XINPUT_GAMEPAD_BACK,XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB,
        XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT,
    };
    for (unsigned i=0;i<sizeof flags/sizeof flags[0];++i)
        if (pad.wButtons & flags[i]) p.buttons|=std::uint32_t{1} << i;
    if (pad.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD) p.buttons|=std::uint32_t{1} <<14;
    if (pad.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD) p.buttons|=std::uint32_t{1} <<15;
    p.hatX=int(bool(pad.wButtons&XINPUT_GAMEPAD_DPAD_RIGHT))-int(bool(pad.wButtons&XINPUT_GAMEPAD_DPAD_LEFT));
    p.hatY=int(bool(pad.wButtons&XINPUT_GAMEPAD_DPAD_UP))-int(bool(pad.wButtons&XINPUT_GAMEPAD_DPAD_DOWN));
    return p;
}

int normalize(DWORD value,UINT low,UINT high) noexcept {
    if (low>=high) return 0;
    const auto clamped=std::clamp<std::uint64_t>(value,low,high);
    return static_cast<int>((clamped-low)*65535/(high-low))-32768;
}

PadInput decodeLegacy(const JOYINFOEX& raw,const JOYCAPSW& caps) noexcept {
    PadInput p{true,normalize(raw.dwXpos,caps.wXmin,caps.wXmax),
               std::clamp(-normalize(raw.dwYpos,caps.wYmin,caps.wYmax),-32768,32767),
               0,0,raw.dwButtons};
    if ((caps.wCaps&JOYCAPS_HASPOV) && raw.dwPOV<36000) {
        constexpr int x[]={0,1,1,1,0,-1,-1,-1};
        constexpr int y[]={1,1,0,-1,-1,-1,0,1};
        const auto sector=((raw.dwPOV+2250)/4500)%8;
        p.hatX=x[sector]; p.hatY=y[sector];
    }
    return p;
}
}

struct PhysicalGamepads::Impl {
    using XGetState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
    HMODULE xinput{};
    XGetState getState{};
    std::array<ULONGLONG,4> nextXInput{}, nextLegacy{};
    std::array<bool,4> legacyCapsValid{};
    std::array<JOYCAPSW,4> legacyCaps{};
    Impl() noexcept {
        // Only search the OS directory, not the current directory or PATH.
        for (const wchar_t* name:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"}) {
            xinput=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!xinput) continue;
            const auto proc=GetProcAddress(xinput,"XInputGetState");
            if (proc) {
                // Both pointers have the Windows ABI, without a mismatched-type cast warning.
                static_assert(sizeof proc==sizeof getState,"Expected equal Win32 procedure pointer sizes");
                std::memcpy(&getState,&proc,sizeof getState);
                break;
            }
            FreeLibrary(xinput); xinput=nullptr;
        }
    }
    ~Impl() { if (xinput) FreeLibrary(xinput); }
    PadInputs sample(const PadBindings& bindings) noexcept {
        PadInputs result{};
        if (!bindings[0].enabled && !bindings[1].enabled) return result;
        const auto now=GetTickCount64();
        bool anyXInput=false;
        if (getState) {
            for (DWORD i=0; i<result.size(); ++i) {
                if (now<nextXInput[i]) continue;
                XINPUT_STATE p{};
                if (getState(i,&p)==ERROR_SUCCESS) {
                    result[i]=decodeXInput(p.Gamepad);
                    anyXInput=true;
                } else nextXInput[i]=now+reconnectDelay;
            }
        }
        // WinMM often exposes XInput pads again as legacy devices; using one
        // backend at a time avoids assigning the same pad to two ports.
        if (anyXInput) return result;
        for (const auto& b:bindings) {
            if (!b.enabled || b.controller<0 || b.controller>=static_cast<int>(result.size())) continue;
            const auto i=static_cast<UINT>(b.controller);
            if (result[i].connected || now<nextLegacy[i]) continue;
            JOYINFOEX info{};
            info.dwSize=sizeof info;
            info.dwFlags=JOY_RETURNX|JOY_RETURNY|JOY_RETURNBUTTONS|JOY_RETURNPOV;
            if (joyGetPosEx(i,&info)==JOYERR_NOERROR) {
                if (!legacyCapsValid[i])
                    legacyCapsValid[i]=joyGetDevCapsW(i,&legacyCaps[i],sizeof(legacyCaps[i]))==JOYERR_NOERROR;
                if (legacyCapsValid[i]) {
                    result[i]=decodeLegacy(info,legacyCaps[i]);
                    continue;
                }
            }
            nextLegacy[i]=now+reconnectDelay;
            legacyCapsValid[i]=false;
        }
        return result;
    }
};

PhysicalGamepads::PhysicalGamepads():impl_(std::make_unique<Impl>()) {}
PhysicalGamepads::~PhysicalGamepads()=default;
void PhysicalGamepads::apply(const PadBindings& bindings,int& directions,int& buttons) noexcept {
    mergePads(bindings,impl_->sample(bindings),directions,buttons);
}
}

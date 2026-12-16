#include "resources.h"
#include "machine.hpp"
#include "audio_win.hpp"
#include "state.hpp"
#include "debugger.hpp"
#include "demo_tools.hpp"
#include "display.hpp"
#include "gamepad.hpp"
#include "desktop_tools.hpp"
#include "desktop_tools_win.hpp"
#include "labs_win.hpp"
#include "video_record.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <commdlg.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <algorithm>
#include <chrono>
#include <cwchar>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
namespace {
using Clock=std::chrono::steady_clock;
constexpr auto period=std::chrono::microseconds(19968);
constexpr wchar_t windowClass[]=L"FloEMU.Native";
constexpr wchar_t title[]=L"Flo-EMU 0.4.2 | Florenzi Emulator";
enum Command { Demo=100, Rom, Basic128, Basic10, LoadBin, MountTape, RunTape, Play,
    Stop, Rewind, Cart, Flash, BigCpu, OpenDisk, ExportDisk, Eject, Pause,
    Fullscreen, Debug, Quit, ToggleAudio, SaveState, SaveEncrypted, LoadState, QuickSave, QuickLoad,
    RomPair, Restart, StepFrame, RecordTape, ExportTape, ExportWav, AutoTape, NewDisk, Directory,
    Demo0,Demo33,Demo36,Demo37,Demo38,Demo42,Demo123,Diagnostic,ExportDiag,ExampleTape,
    ToggleCrt, Screenshot, OutputSettings, Pad1Settings, Pad2Settings, KeyboardJoy,
    RememberRom, ForgetRom, NewWindow, External,
    RecentStateSave, RecentStateLoad, Back5, Back50, Paste, Keypad, Labs,
    RecordGif, RecordWebm, StopVideo };
struct Password {
    std::string utf8;
    ~Password() { if (!utf8.empty()) SecureZeroMemory(utf8.data(),utf8.size()); }
};
struct PasswordRequest {
    Password* value;
    bool saving;
};
INT_PTR CALLBACK passwordProcedure(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
    constexpr int primary=1001, confirmation=1002;
    auto* context=reinterpret_cast<PasswordRequest*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if (msg==WM_INITDIALOG) {
        context=reinterpret_cast<PasswordRequest*>(lp);
        SetWindowLongPtrW(dialog,DWLP_USER,lp);
        SetWindowTextW(dialog,context->saving?L"Proteggi il salvataggio":L"Apri il salvataggio protetto");
        const auto font=GetStockObject(DEFAULT_GUI_FONT);
        auto control=[&](const wchar_t* type,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id) {
            RECT r{x,y,x+w,y+h};
            MapDialogRect(dialog,&r);
            HWND child=CreateWindowExW(id==primary||id==confirmation?WS_EX_CLIENTEDGE:0,type,text,
                WS_CHILD|WS_VISIBLE|style,r.left,r.top,r.right-r.left,r.bottom-r.top,dialog,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
            return child;
        };
        control(L"STATIC",L"Password",0,8,7,130,12,0);
        const auto input=control(L"EDIT",L"",WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,8,20,184,15,primary);
        SendMessageW(input,EM_SETLIMITTEXT,256,0);
        const int y=context->saving?68:42;
        if (context->saving) {
            control(L"STATIC",L"Conferma password (minimo 8 caratteri)",0,8,36,184,12,0);
            const auto confirm=control(L"EDIT",L"",WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,8,49,184,15,confirmation);
            SendMessageW(confirm,EM_SETLIMITTEXT,256,0);
        }
        control(L"BUTTON",L"OK",WS_TABSTOP|BS_DEFPUSHBUTTON,86,y,50,14,IDOK);
        control(L"BUTTON",L"Annulla",WS_TABSTOP|BS_PUSHBUTTON,142,y,50,14,IDCANCEL);
        SetFocus(input);
        return FALSE;
    }
    if (!context) return FALSE;
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(dialog,IDCANCEL);
        return TRUE;
    }
    if (msg==WM_COMMAND && LOWORD(wp)==IDOK) {
        wchar_t value[257]{}, echoed[257]{};
        const int length=GetDlgItemTextW(dialog,primary,value,257);
        if (context->saving) GetDlgItemTextW(dialog,confirmation,echoed,257);
        int characters=0;
        for (int i=0;i<length;++i) if (value[i]<0xdc00 || value[i]>0xdfff) ++characters;
        const bool good=length>0 && (!context->saving || (characters>=8 && std::wcscmp(value,echoed)==0));
        const int needed=good?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value,length,nullptr,0,nullptr,nullptr):0;
        if (needed>0) {
            context->value->utf8.resize(needed);
            WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value,length,context->value->utf8.data(),needed,nullptr,nullptr);
        }
        SecureZeroMemory(value,sizeof value);
        SecureZeroMemory(echoed,sizeof echoed);
        if (needed>0) {
            SetDlgItemTextW(dialog,primary,L"");
            if (context->saving) SetDlgItemTextW(dialog,confirmation,L"");
            EndDialog(dialog,IDOK);
        } else {
            MessageBoxW(dialog,context->saving?L"Usa almeno 8 caratteri e ripeti la stessa password.":
                L"Inserisci la password.",L"Flo-EMU",MB_OK|MB_ICONWARNING);
        }
        return TRUE;
    }
    return FALSE;
}
bool requestPassword(HWND parent,Password& password,bool saving) {
    struct alignas(DWORD) { DLGTEMPLATE header; WORD menu, cls, title; } layout{};
    layout.header.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
    layout.header.cx=200;
    layout.header.cy=saving?90:64;
    PasswordRequest req{&password,saving};
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.header,parent,
                                              passwordProcedure,reinterpret_cast<LPARAM>(&req));
    if (result==-1) throw std::runtime_error("Impossibile aprire la finestra password.");
    return result==IDOK;
}
struct IntField { const wchar_t* name; int value, maximum; };
struct IntForm { const wchar_t* title; std::vector<IntField> fields; };
INT_PTR CALLBACK intFormProcedure(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
    auto* form=reinterpret_cast<IntForm*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<IntForm*>(lp);
        SetWindowLongPtrW(dialog,DWLP_USER,lp);
        SetWindowTextW(dialog,form->title);
        const auto font=GetStockObject(DEFAULT_GUI_FONT);
        auto add=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id) {
            RECT r{x,y,x+w,y+h}; MapDialogRect(dialog,&r);
            const auto c=CreateWindowExW(cls[0]==L'E'?WS_EX_CLIENTEDGE:0,cls,text,style|WS_CHILD|WS_VISIBLE,
                r.left,r.top,r.right-r.left,r.bottom-r.top,dialog,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                GetModuleHandleW(nullptr),nullptr);
            SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
            return c;
        };
        int y=8;
        int n=100;
        for(const auto& field:form->fields) {
            const auto label=std::wstring(field.name)+L" (0-"+std::to_wstring(field.maximum)+L")";
            add(L"STATIC",label.c_str(),0,8,y+2,142,14,0);
            auto input=add(L"EDIT",std::to_wstring(field.value).c_str(),WS_TABSTOP|ES_NUMBER,156,y,45,15,n++);
            SendMessageW(input,EM_SETLIMITTEXT,3,0);
            y+=20;
        }
        add(L"BUTTON",L"OK",BS_DEFPUSHBUTTON|WS_TABSTOP,92,y,50,14,IDOK);
        add(L"BUTTON",L"Annulla",BS_PUSHBUTTON|WS_TABSTOP,151,y,50,14,IDCANCEL);
        return TRUE;
    }
    if(!form) return FALSE;
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(dialog,IDCANCEL); return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(wp)==IDOK) {
        for(std::size_t n=0;n<form->fields.size();++n) {
            BOOL valid=FALSE;
            const auto value=GetDlgItemInt(dialog,100+static_cast<int>(n),&valid,FALSE);
            if(!valid || value>static_cast<unsigned>(form->fields[n].maximum)) {
                MessageBoxW(dialog,L"Inserisci i valori negli intervalli indicati.",L"Flo-EMU",MB_OK|MB_ICONWARNING);
                return TRUE;
            }
        }
        for(std::size_t n=0;n<form->fields.size();++n)
            form->fields[n].value=static_cast<int>(GetDlgItemInt(dialog,100+static_cast<int>(n),nullptr,FALSE));
        EndDialog(dialog,IDOK); return TRUE;
    }
    return FALSE;
}
bool editSettings(HWND parent,IntForm& form) {
    struct alignas(DWORD) { DLGTEMPLATE header; WORD menu, cls, title; } layout{};
    layout.header.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
    layout.header.cx=210;
    layout.header.cy=static_cast<short>(30+20*form.fields.size());
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.header,parent,
                                              intFormProcedure,reinterpret_cast<LPARAM>(&form));
    if(result==-1) throw std::runtime_error("Impossibile aprire le regolazioni.");
    return result==IDOK;
}
std::filesystem::path romBookmark() {
    wchar_t root[4096]{};
    const auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,4096);
    if(!n || n>=4096) throw std::runtime_error("Cartella dati utente non disponibile.");
    return std::filesystem::path(root)/L"Flo-EMU"/L"rom.txt";
}
void launchWindows(const std::filesystem::path& path) {
    if(path.empty()) return;
    STARTUPINFOW startup{};
    startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    const auto dir=path.parent_path();
    if(!CreateProcessW(path.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,dir.c_str(),&startup,&process))
        throw std::runtime_error("Impossibile avviare il programma selezionato.");
    CloseHandle(process.hThread); CloseHandle(process.hProcess);
}
// Il buffer GDI viene riutilizzato finché la dimensione non cambia.
struct PaintBuffer {
    HDC dc{};
    HBITMAP image{};
    HGDIOBJ original{};
    int width{}, height{};
    PaintBuffer()=default;
    PaintBuffer(const PaintBuffer&)=delete;
    PaintBuffer& operator=(const PaintBuffer&)=delete;
    ~PaintBuffer() { reset(); }
    void reset() {
        if (!dc) return;
        SelectObject(dc,original);
        DeleteObject(image);
        DeleteDC(dc);
        dc=nullptr;
    }
    bool fit(HDC target,int w,int h) {
        if (dc && width==w && height==h) return true;
        const HDC next=CreateCompatibleDC(target);
        if (!next) return false;
        const HBITMAP bmp=CreateCompatibleBitmap(target,w,h);
        if (!bmp) { DeleteDC(next); return false; }
        const HGDIOBJ stock=SelectObject(next,bmp);
        if (!stock || stock==HGDI_ERROR) {
            DeleteObject(bmp); DeleteDC(next); return false;
        }
        reset();
        dc=next; image=bmp; original=stock; width=w; height=h;
        return true;
    }
};
struct App {
    flo::Machine machine;
    flo::WaveOutput speaker;
    flo::PhysicalGamepads gamepads;
    flo::RewindHistory history;
    flo::KeyPaste paste;
    flo::VideoRecorder recorder;
    flo::PadBindings pads{{{false,0,25,0,1},{false,1,25,0,1}}};
    flo::CrtDisplay crt;
    flo::CrtOptions crtOptions;
    std::vector<std::filesystem::path> romPaths;
    unsigned paintCount{}, bufferedCount{};
    PaintBuffer paintBuffer;
    int keyboardDirections{255}, keyboardButtons{255};
    int soundVolume{45}, tapeVolume{10};
    bool crtOn{}, joystickKeys{};
    flo::Bytes quickState;
    std::vector<std::uint32_t> pixels=std::vector<std::uint32_t>(640*200);
    BITMAPINFO bitmap{};
    HWND window{};
    HMENU menu{};
    WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
    bool paused{}, full{}, dialog{};
    std::uint64_t autoplayFrame{};
    App() {
        bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth=640;
        bitmap.bmiHeader.biHeight=-200;
        bitmap.bmiHeader.biPlanes=1;
        bitmap.bmiHeader.biBitCount=32;
        bitmap.bmiHeader.biCompression=BI_RGB;
    }
    void resetSoundQueue() {
        speaker.flush();
        machine.bus.audio.pcm.clear();
    }
    void modal(bool active) {
        dialog=active;
        resetSoundQueue();
        machine.bus.audio.enabled=false;
        machine.bus.keys.fill(0);
        keyboardDirections=keyboardButtons=255;
        machine.bus.directions=machine.bus.buttons=255;
    }
    void frame() {
        machine.render(pixels.data());
        InvalidateRect(window,nullptr,FALSE);
        UpdateWindow(window);
    }
    void paint() {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(window,&ps);
        RECT r{};
        GetClientRect(window,&r);
        const int sw=r.right, sh=r.bottom;
        if (sw>0 && sh>0) {
            const int w=std::max(1,std::min(sw,sh*16/10)), h=std::max(1,std::min(sh,sw*10/16));
            const int x=(sw-w)/2, y=(sh-h)/2;
            const auto& shown=crtOn?crt.draw(pixels,crtOptions):pixels;
            const int height=crtOn?400:200;
            bitmap.bmiHeader.biHeight=-height;
            const auto black=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            const auto draw=[&](HDC out) {
                SetStretchBltMode(out,COLORONCOLOR);
                const int lines=StretchDIBits(out,x,y,w,h,0,0,640,height,
                    shown.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
                return lines!=0 && lines!=static_cast<int>(GDI_ERROR);
            };
            // Componi bande e immagine fuori schermo: la finestra riceve
            // il fotogramma finito, senza passare da un riempimento nero.
            if (paintBuffer.fit(dc,sw,sh) && FillRect(paintBuffer.dc,&r,black) &&
                draw(paintBuffer.dc) && BitBlt(dc,0,0,sw,sh,paintBuffer.dc,0,0,SRCCOPY)) {
                ++bufferedCount;
            } else {
                // In caso di risorse GDI esaurite, cancella solo i bordi.
                const RECT bars[]={{0,0,sw,y},{0,y+h,sw,sh},{0,y,x,y+h},{x+w,y,sw,y+h}};
                for(const auto& bar:bars) FillRect(dc,&bar,black);
                draw(dc);
            }
            ++paintCount;
        }
        EndPaint(window,&ps);
    }
    std::filesystem::path choose(const wchar_t* filter,const wchar_t* extension=nullptr) {
        const bool save=extension!=nullptr;
        wchar_t file[4096]{};
        OPENFILENAMEW p{};
        p.lStructSize=sizeof p; p.hwndOwner=window; p.lpstrFilter=filter;
        p.lpstrFile=file; p.nMaxFile=4096;
        p.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        p.lpstrDefExt=extension;
        if (save?GetSaveFileNameW(&p):GetOpenFileNameW(&p)) return file;
        return {};
    }
    void cleanDisk() const {
        if (machine.bus.tapeRecorder) throw std::runtime_error("Ferma prima la registrazione della cassetta.");
        if (machine.bus.disk && machine.bus.disk->dirty)
            throw std::runtime_error("Esporta prima il floppy modificato.");
    }
    void runFrame() {
        auto& m=machine;
        auto& audio=m.bus.audio;
        audio.enabled=speaker.active() || recorder.needsAudio();
        audio.volume=soundVolume/100.;
        audio.tapeLevel=tapeVolume/100.;
        m.bus.directions=keyboardDirections;
        m.bus.buttons=keyboardButtons;
        gamepads.apply(pads,m.bus.directions,m.bus.buttons);
        flo::mergeVirtualJoystick(window,m.bus.directions,m.bus.buttons);
        if(autoplayFrame && m.bus.frames>=autoplayFrame) {
            autoplayFrame=0;
            if(!m.bus.wave.empty()&&!m.bus.tapeRecorder) {
                m.bus.playing=true;
                paste.enqueue(m.bus.model,L"RUN\"CASS:\"\n");
            }
        }
        const auto hostKeys=m.bus.keys;
        paste.advance(m.bus);
        try { m.runFrame(); }
        catch (...) { m.bus.keys=hostKeys; throw; }
        m.bus.keys=hostKeys;
        if(!m.bus.tapeRecorder) history.capture(m);
        if(recorder.active()) {
            m.render(pixels.data());
            if(recorder.submit(pixels,audio.pcm)) recorder.stop();
        }
        if (speaker.active()) {
            speaker.submit(audio.pcm);
            if (!speaker.active()) {
                audio.enabled=recorder.needsAudio();
                CheckMenuItem(menu,ToggleAudio,MF_BYCOMMAND|MF_UNCHECKED);
            }
        }
        audio.pcm.clear();
    }
    static void writeStateFile(const std::filesystem::path& path,const flo::Bytes& data) {
        // Keep the previous save intact if writing or the final replacement fails.
        auto temp=path;
        temp+=L".tmp-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
        const HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                                   FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE) throw std::runtime_error("Impossibile creare il salvataggio.");
        DWORD count=0;
        const auto size=static_cast<DWORD>(data.size());
        const bool written=WriteFile(h,data.data(),size,&count,nullptr) && count==size && FlushFileBuffers(h);
        const bool closed=CloseHandle(h);
        if (!written || !closed || !MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(temp.c_str());
            throw std::runtime_error("Impossibile scrivere il salvataggio.");
        }
    }
    void fullscreen() {
        if (!full) {
            MONITORINFO m{sizeof m};
            GetWindowPlacement(window,&placement);
            GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);
            SetMenu(window,nullptr);
            SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE);
            SetWindowPos(window,nullptr,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,
                         m.rcMonitor.bottom-m.rcMonitor.top,SWP_NOZORDER|SWP_FRAMECHANGED);
        } else {
            SetWindowLongPtrW(window,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);
            SetMenu(window,menu);
            SetWindowPlacement(window,&placement);
            SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
        }
        full=!full;
    }
    void key(WPARAM vk,bool down) {
        // Matrice fisica del PC128; righe e colonne seguono profiles.py.
        static constexpr int pc128[9][8]={
            {'N','M',VK_OEM_COMMA,VK_OEM_4,VK_SPACE,'X','Z',VK_SHIFT},
            {VK_BACK,VK_INSERT,VK_OEM_MINUS,VK_RIGHT,VK_DOWN,VK_LEFT,VK_UP,VK_TAB},
            {'J','K','L',0,'B','V','C',VK_CAPITAL},
            {'H','G','F','D','S','A',VK_HOME,VK_F1},
            {'U','I','O','P',VK_OEM_PERIOD,VK_OEM_PLUS,VK_RETURN,VK_F2},
            {'Y','T','R','E','W','Q',VK_CONTROL,VK_F3},
            {'7','8','9','0',VK_OEM_7,VK_OEM_6,VK_MENU,VK_F4},
            {'6','5','4','3','2','1',VK_ESCAPE,VK_F5},
            {VK_OEM_102,0,0,0,0,0,0,0}};
        static constexpr int thomson[9][8]={
            {'N',VK_OEM_COMMA,VK_OEM_PERIOD,0,VK_SPACE,'X','W',VK_SHIFT},
            {VK_BACK,VK_INSERT,VK_OEM_102,VK_RIGHT,VK_DOWN,VK_LEFT,VK_UP,VK_TAB},
            {'J','K','L','M','B','V','C',VK_CAPITAL},
            {'H','G','F','D','S','Q',VK_HOME,VK_F1},
            {'U','I','O','P',VK_OEM_2,VK_OEM_PLUS,VK_RETURN,VK_F2},
            {'Y','T','R','E','Z','A',VK_CONTROL,VK_F3},
            {'7','8','9','0',VK_OEM_MINUS,VK_OEM_6,VK_MENU,VK_F4},
            {'6','5','4','3','2','1',VK_ESCAPE,VK_F5},
            {VK_OEM_4,VK_OEM_6,0,0,0,0,0,0}};
        const auto& contacts=machine.bus.model==flo::Model::pc128?pc128:thomson;
        const bool joyOnly=joystickKeys&&(vk==VK_UP||vk==VK_DOWN||vk==VK_LEFT||vk==VK_RIGHT||vk==VK_SPACE);
        for (int r=0;!joyOnly&&r<9;++r) for (int c=0;c<8;++c)
            if (contacts[r][c] && WPARAM(contacts[r][c])==vk) {
                if (down) machine.bus.keys[r]|=1<<c; else machine.bus.keys[r]&=~(1<<c);
            }
        const int mask=vk==VK_NUMPAD8||(joystickKeys&&vk==VK_UP)?1:
                       vk==VK_NUMPAD2||(joystickKeys&&vk==VK_DOWN)?2:
                       vk==VK_NUMPAD4||(joystickKeys&&vk==VK_LEFT)?4:
                       vk==VK_NUMPAD6||(joystickKeys&&vk==VK_RIGHT)?8:0;
        if (down) keyboardDirections&=~mask; else keyboardDirections|=mask;
        if (vk==VK_NUMPAD0||(joystickKeys&&vk==VK_SPACE)) {
            if (down) keyboardButtons&=~64; else keyboardButtons|=64;
        }
    }
    void basic(int button) {
        auto& m=machine;
        if (m.bus.firmware.empty()) throw std::runtime_error("Apri prima una ROM.");
        cleanDisk();
        auto disk=std::move(m.bus.disk);
        auto cart=std::move(m.bus.cartridge);
        auto wave=std::move(m.bus.wave);
        auto tape=std::move(m.bus.tapeData);
        m.reset(m.bus.firmware,m.bus.model);
        m.bus.disk=std::move(disk); m.bus.cartridge=std::move(cart); m.bus.wave=std::move(wave);
        m.bus.tapeData=std::move(tape);
        for (int i=0;i<100;++i) {
            m.bus.keys[7]=(i>=83&&i<89)?(button==1?32:16):0;
            m.runFrame();
        }
    }
    static std::string digest(const flo::Bytes& data) {
        unsigned char hash[32]{};
        BCRYPT_ALG_HANDLE algorithm{};
        if (BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)!=0)
            throw std::runtime_error("SHA-256 non disponibile.");
        BCRYPT_HASH_HANDLE state{};
        DWORD bytes{}, returned{};
        auto status=BCryptGetProperty(algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&bytes),
                                      sizeof bytes,&returned,0);
        flo::Bytes storage;
        if (status==0) {
            storage.resize(bytes);
            status=BCryptCreateHash(algorithm,&state,storage.data(),bytes,nullptr,0,0);
        }
        if (status==0) status=BCryptHashData(state,const_cast<PUCHAR>(data.data()),static_cast<ULONG>(data.size()),0);
        if (status==0) status=BCryptFinishHash(state,hash,sizeof hash,0);
        if (state) BCryptDestroyHash(state);
        BCryptCloseAlgorithmProvider(algorithm,0);
        if (status!=0) throw std::runtime_error("Impossibile verificare il firmware.");
        std::string s;
        const char* hex="0123456789abcdef";
        for (unsigned v:hash) { s+=hex[v>>4]; s+=hex[v&15]; }
        return s;
    }
    static std::optional<flo::Model> identifyRom(const flo::Bytes& data) {
        if(data.size()!=65536) return {};
        const auto sha=digest(data);
        if (sha=="0971e6e33c2ec6547424323bfcf9467182edd751caa4f8818d387cc80b3bdb2d") return flo::Model::mo5nr;
        if (sha=="0260b41a21339eec156a941f6b24826891060c8b6402fcb66a4004d49138d8db" ||
            sha=="9d387585f1df53207bafb7926053d3e541b8b8cc38aacab8fece92bc99ac95dd" ||
            sha=="357135a8804f97148fcf30e6ea96c800005570bb0c6906b40d15ca9e30e4fc9b") return flo::Model::mo6;
        if (sha=="73bd613fe171d6486a1a0ae50d526a643c0201a904081d215cd4646876a0e038" || data==flo::diagnosticRom())
            return flo::Model::pc128;
        return {};
    }
    void openRom(std::vector<std::filesystem::path> paths) {
        if (paths.empty() || paths.size()>2) throw std::runtime_error("Configura una ROM oppure due chip.");
        auto data=flo::readFile(paths.front(),paths.size()==1?65536:32768);
        if(paths.size()==2) {
            const auto other=flo::readFile(paths.back(),32768);
            data.insert(data.end(),other.begin(),other.end());
        }
        auto model=identifyRom(data);
        if(!model && paths.size()==2 && data.size()==65536) {
            std::rotate(data.begin(),data.begin()+32768,data.end());
            model=identifyRom(data);
        }
        if(!model) throw std::runtime_error("ROM PC128, MO6 o MO5NR non riconosciuta.");
        cleanDisk(); machine.reset(std::move(data),*model);
        romPaths=std::move(paths); autoplayFrame=0;
    }
    void restoreRomBookmark() {
        try {
            std::ifstream in(romBookmark());
            std::vector<std::filesystem::path> paths;
            for (std::string value; paths.size()<2&&std::getline(in,value);)
                if(!value.empty()) paths.push_back(std::filesystem::u8path(value));
            if(!paths.empty()) openRom(std::move(paths));
        } catch (const std::exception&) { /* unavailable removable media: keep demo */ }
    }
    void restart() {
        cleanDisk();
        auto& m=machine;
        auto firmware=std::move(m.bus.firmware); const auto model=m.bus.model;
        auto disk=std::move(m.bus.disk); auto cart=std::move(m.bus.cartridge);
        auto tape=std::move(m.bus.tapeData); auto wave=std::move(m.bus.wave);
        const auto mode=m.bus.demoMode;
        if(firmware.empty()) flo::selectDemoMode(m,mode);
        else m.reset(std::move(firmware),model);
        m.bus.disk=std::move(disk); m.bus.cartridge=std::move(cart);
        m.bus.tapeData=std::move(tape); m.bus.wave=std::move(wave);
        if(m.bus.cartridge) m.bus.cartridge->bank=0;
        autoplayFrame=0;
    }
    void action(int id) {
        auto& m=machine;
        switch(id) {
        case Demo: case Demo123: case Demo0: case Demo33: case Demo36: case Demo37: case Demo38: case Demo42:
        case Rom: case RomPair: case Restart: case Basic128: case Basic10: case LoadBin:
        case RunTape: case MountTape: case RecordTape: case AutoTape: case Cart: case BigCpu: case Flash:
        case OpenDisk: case Eject: case LoadState: case QuickLoad: case RecentStateLoad: case Debug: case Diagnostic:
            history.clear(); paste.clear(); autoplayFrame=0; break;
        default: break;
        }
        switch(id) {
        case Quit: SendMessageW(window,WM_CLOSE,0,0); return;
        case Demo: case Demo123: case Demo0: case Demo33: case Demo36: case Demo37: case Demo38: case Demo42: {
            cleanDisk(); romPaths.clear(); autoplayFrame=0;
            int mode=id==Demo0?0:id==Demo33?33:id==Demo36?36:id==Demo37?37:id==Demo38?38:id==Demo42?42:123;
            flo::selectDemoMode(m,mode); break;
        }
        case Rom: case RomPair: {
            const auto p1=choose(L"Firmware MO (*.rom;*.bin)\0*.rom;*.bin\0Tutti i file\0*.*\0");
            if(p1.empty()) break;
            if(id==Rom) openRom({p1});
            else {
                const auto p2=choose(L"Secondo chip (*.rom;*.bin)\0*.rom;*.bin\0Tutti i file\0*.*\0");
                if(!p2.empty()) openRom({p1,p2});
            }
            break;
        }
        case Restart: restart(); break;
        case StepFrame: paused=true; runFrame(); break;
        case RememberRom: {
            if(romPaths.empty()) throw std::runtime_error("Apri prima una ROM da salvare.");
            const auto path=romBookmark();
            std::filesystem::create_directories(path.parent_path());
            std::string values;
            for(const auto& rom:romPaths) values+=rom.u8string()+"\n";
            writeStateFile(path,flo::Bytes(values.begin(),values.end())); break;
        }
        case ForgetRom: std::filesystem::remove(romBookmark()); break;
        case NewWindow: {
            wchar_t path[4096]{};
            const auto n=GetModuleFileNameW(nullptr,path,4096);
            if(!n||n>=4096) throw std::runtime_error("Percorso di Flo-EMU non disponibile.");
            launchWindows(path); break;
        }
        case External: launchWindows(choose(L"Programma DCMOTO (*.exe)\0*.exe\0")); break;
        case Diagnostic: cleanDisk(); m.reset(flo::diagnosticRom()); romPaths.clear(); autoplayFrame=0; break;
        case ExportDiag: case ExampleTape: case NewDisk: {
            const auto path=id==ExportDiag?choose(L"ROM (*.rom)\0*.rom\0",L"rom"):
                id==ExampleTape?choose(L"Cassetta MO (*.k7)\0*.k7\0",L"k7"):
                choose(L"Floppy (*.fd)\0*.fd\0",L"fd");
            if(!path.empty()) writeStateFile(path,id==ExportDiag?flo::diagnosticRom():
                                             id==ExampleTape?flo::sampleTape():flo::blankDisk());
            break;
        }
        case Basic128: basic(1); break;
        case Basic10: basic(2); break;
        case LoadBin: {
            auto path=choose(L"Programma binario (*.bin)\0*.bin\0");
            if (!path.empty()) m.loadProgram(flo::readFile(path,0x7000),0x3000);
            break;
        }
        case MountTape: case RunTape: {
            auto path=choose(L"Cassetta MO (*.k7;*.k5;*.wav)\0*.k7;*.k5;*.wav\0");
            if (!path.empty()) {
                autoplayFrame=0;
                m.loadTape(flo::readFile(path,flo::wavCassetteLimit),id==RunTape);
            }
            break;
        }
        case Play:
            if(m.bus.tapeRecorder) throw std::runtime_error("Ferma prima la registrazione.");
            if (m.bus.wave.empty()) throw std::runtime_error("Nessuna cassetta inserita.");
            m.bus.playing=true; break;
        case Stop: autoplayFrame=0; m.stopTape(); break;
        case Rewind: autoplayFrame=0; m.stopTape(); m.bus.position=0; break;
        case RecordTape: autoplayFrame=0; m.startTapeRecording(); paused=false; break;
        case AutoTape:
            if(m.bus.wave.empty()) throw std::runtime_error("Nessuna cassetta inserita.");
            basic(2); m.bus.position=0; autoplayFrame=m.bus.frames+50; paused=false; break;
        case ExportTape: case ExportWav: {
            const auto path=id==ExportTape?choose(L"Cassetta MO (*.k7)\0*.k7\0",L"k7"):
                choose(L"Audio PCM (*.wav)\0*.wav\0",L"wav");
            if(!path.empty()) {
                if(id==ExportTape) writeStateFile(path,m.exportTape());
                else writeStateFile(path,m.exportTapeWav());
            }
            break;
        }
        case Cart: case Flash: case BigCpu: {
            auto path=choose(L"Cartuccia (*.rom;*.bin;*.m7)\0*.rom;*.bin;*.m7\0Tutti i file\0*.*\0");
            if (!path.empty()) {
                flo::Cartridge cart(flo::readFile(path,524288),id==Cart?flo::CartKind::standard:
                                    id==Flash?flo::CartKind::flash:flo::CartKind::cpu);
                cleanDisk(); m.bus.disk.reset(); m.bus.cartridge=std::move(cart); restart();
            }
            break;
        }
        case OpenDisk: {
            cleanDisk();
            if(m.bus.firmware.empty()) throw std::runtime_error("Apri prima una ROM PC128.");
            auto path=choose(L"Floppy (*.fd;*.sap)\0*.fd;*.sap\0");
            if (path.empty()) break;
            auto fw=choose(L"Firmware CD90-640 (*.rom)\0*.rom\0");
            if (fw.empty()) break;
            auto control=flo::readFile(fw,4096);
            if (digest(control)!="742cf0541e5caf683a8cc8609632b1fd1b2db58c55998b02f165c374447a3e2b")
                throw std::runtime_error("Controller CD90-640 non riconosciuto.");
            flo::Disk disk(flo::readFile(path,1400000),std::move(control),true);
            m.bus.cartridge.reset(); m.bus.disk=std::move(disk); restart();
            break;
        }
        case ExportDisk: {
            if (!m.bus.disk) throw std::runtime_error("Nessun floppy inserito.");
            auto path=choose(L"Floppy (*.fd)\0*.fd\0",L"fd");
            if (path.empty()) break;
            auto& data=m.bus.disk->data;
            std::ofstream out(path,std::ios::binary);
            if (!out.write(reinterpret_cast<const char*>(data.data()),data.size()).flush())
                throw std::runtime_error("Impossibile scrivere il floppy.");
            m.bus.disk->dirty=false;
            break;
        }
        case Eject: cleanDisk(); m.bus.disk.reset(); m.bus.cart=0; m.bus.cartridge.reset();
                    m.bus.wave.clear(); m.bus.tapeData.clear(); m.bus.directTape=false;
                    m.bus.playing=false; m.bus.position=0; restart(); break;
        case ToggleCrt:
            crtOn=!crtOn; CheckMenuItem(menu,ToggleCrt,MF_BYCOMMAND|(crtOn?MF_CHECKED:MF_UNCHECKED)); break;
        case Screenshot: {
            const auto path=choose(L"Immagine PNG (*.png)\0*.png\0",L"png");
            if(!path.empty()) {
                m.render(pixels.data());
                if(crtOn) writeStateFile(path,flo::encodePng(crt.draw(pixels,crtOptions),640,400));
                else {
                    auto doubled=crt.draw(pixels,{0,0,0,0});
                    writeStateFile(path,flo::encodePng(doubled,640,400));
                }
            }
            break;
        }
        case OutputSettings: {
            IntForm form{L"Regolazioni video e audio",{{L"Linee CRT",crtOptions.lines,200},{L"Curvatura CRT",crtOptions.curve,40},
                {L"Bagliore",crtOptions.glow,100},{L"Maschera colore",crtOptions.mask,100},
                {L"Volume",soundVolume,100},{L"Volume nastro",tapeVolume,100}}};
            if(editSettings(window,form)) {
                const auto& f=form.fields;
                crtOptions={f[0].value,f[1].value,f[2].value,f[3].value};
                soundVolume=f[4].value; tapeVolume=f[5].value;
            }
            break;
        }
        case KeyboardJoy:
            joystickKeys=!joystickKeys;
            CheckMenuItem(menu,KeyboardJoy,MF_BYCOMMAND|(joystickKeys?MF_CHECKED:MF_UNCHECKED)); break;
        case Pad1Settings: case Pad2Settings: {
            auto& p=pads[id==Pad1Settings?0:1];
            IntForm form{id==Pad1Settings?L"Gamepad fisico: porta 1":L"Gamepad fisico: porta 2",
                {{L"Abilitato",p.enabled?1:0,1},{L"Indice controller",p.controller,3},{L"Zona morta",p.deadZone,95},
                 {L"Pulsante A",p.fire,31},{L"Pulsante B",p.second,31}}};
            if(editSettings(window,form)) {
                const auto& f=form.fields;
                p={f[0].value!=0,f[1].value,f[2].value,f[3].value,f[4].value};
            }
            break;
        }
        case ToggleAudio:
            if (speaker.active()) speaker.close();
            else if (!speaker.open()) throw std::runtime_error("Nessuna uscita audio Windows disponibile.");
            m.bus.audio.enabled=speaker.active();
            CheckMenuItem(menu,ToggleAudio,MF_BYCOMMAND|(speaker.active()?MF_CHECKED:MF_UNCHECKED));
            break;
        case SaveState: case SaveEncrypted: {
            auto path=choose(L"Stato Flo-EMU (*.state)\0*.state\0",L"state");
            if (path.empty()) break;
            Password password;
            if (id==SaveEncrypted && !requestPassword(window,password,true)) break;
            writeStateFile(path,flo::encodeState(m,password.utf8));
            break;
        }
        case LoadState: {
            auto path=choose(L"Stato Flo-EMU (*.state)\0*.state\0");
            if (path.empty()) break;
            auto data=flo::readFile(path,flo::stateMaxSize);
            Password password;
            const bool encrypted=data.size()>=6 && std::equal(data.begin(),data.begin()+6,"PC128E");
            if (encrypted && !requestPassword(window,password,false)) break;
            flo::decodeState(m,data,password.utf8);
            break;
        }
        case QuickSave: quickState=flo::encodeState(m); break;
        case QuickLoad:
            if (quickState.empty()) throw std::runtime_error("Nessun salvataggio rapido.");
            flo::decodeState(m,quickState); break;
        case Pause: paused=!paused; CheckMenuItem(menu,Pause,MF_BYCOMMAND|(paused?MF_CHECKED:MF_UNCHECKED)); break;
        case Fullscreen: fullscreen(); break;
        case RecentStateSave: {
            auto state=flo::encodeState(m);
            writeStateFile(flo::localStatePath(state),state); break;
        }
        case RecentStateLoad: {
            auto identity=flo::encodeState(m);
            flo::decodeState(m,flo::readFile(flo::localStatePath(identity),flo::stateMaxSize)); break;
        }
        case Back5: case Back50:
            if(m.bus.tapeRecorder) throw std::runtime_error("Ferma prima la registrazione.");
            if(!history.back(m,id==Back5?5:50)) throw std::runtime_error("Cronologia insufficiente.");
            paste.clear(); autoplayFrame=0; paused=true; break;
        case Paste: paste.enqueue(m.bus.model,flo::clipboardText(window)); break;
        case Directory: paste.enqueue(m.bus.model,L"DIR\n"); break;
        case Keypad: flo::openVirtualKeyboard(window,m); break;
        case Labs: flo::openLabs(window,m); break;
        case RecordGif: case RecordWebm: {
            if(recorder.active()) throw std::runtime_error("Termina prima la registrazione video.");
            const auto path=id==RecordGif?choose(L"Animazione GIF (*.gif)\0*.gif\0",L"gif"):
                choose(L"Video WebM (*.webm)\0*.webm\0",L"webm");
            if(!path.empty()) recorder.start(path);
            break;
        }
        case StopVideo: recorder.stop(); break;
        case Debug: flo::openDebugger(window,m); break;
        }
        frame();
    }
};
void runAction(App& app,int id) {
    app.modal(true);
    try { app.action(id); }
    catch (const std::exception& e) { MessageBoxA(app.window,e.what(),"Flo-EMU",MB_ICONWARNING|MB_OK); }
    app.modal(false);
}
LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if (message==WM_NCCREATE) {
        const auto cs=reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if (!a) return DefWindowProcW(window,message,wp,lp);
    switch(message) {
    case WM_PAINT: a->paint(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_COMMAND: runAction(*a,LOWORD(wp)); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (wp=='V' && (GetKeyState(VK_CONTROL)&0x8000)) {
            if (!(lp & (1L<<30))) runAction(*a,Paste);
            return 0;
        }
        if (wp==VK_F9 || wp==VK_F10 || wp==VK_F11 || wp==VK_F12 || wp==VK_PAUSE || (wp==VK_ESCAPE && a->full)) {
            if (!(lp & (1L<<30))) runAction(*a,wp==VK_F9?QuickSave:wp==VK_F10?QuickLoad:wp==VK_F12?Debug:wp==VK_PAUSE?Pause:Fullscreen);
            return 0;
        }
        a->key(wp,true);
        if (message==WM_KEYDOWN) return 0;
        break;
    case WM_KEYUP: case WM_SYSKEYUP:
        a->key(wp,false);
        if (message==WM_KEYUP) return 0;
        break;
    case WM_KILLFOCUS: a->machine.bus.keys.fill(0);
        a->keyboardDirections=a->keyboardButtons=255;
        a->machine.bus.directions=a->machine.bus.buttons=255; return 0;
    case WM_CLOSE:
        if (a->machine.bus.tapeRecorder &&
            MessageBoxW(window,L"Uscire senza esportare la registrazione della cassetta?",L"Flo-EMU",
                        MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return 0;
        if (a->machine.bus.disk && a->machine.bus.disk->dirty &&
            MessageBoxW(window,L"Uscire senza esportare il floppy modificato?",L"Flo-EMU",
                        MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return 0;
        try { a->recorder.stop(); }
        catch(const std::exception& e) { MessageBoxA(window,e.what(),"Flo-EMU",MB_OK|MB_ICONWARNING); }
        DestroyWindow(window); return 0;
    case WM_DESTROY: flo::closeTools(window); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}
void addMenu(HMENU root,const wchar_t* label,std::initializer_list<std::pair<int,const wchar_t*>> commands) {
    HMENU menu=CreatePopupMenu();
    for (auto [id,text]:commands) AppendMenuW(menu,MF_STRING,id,text);
    AppendMenuW(root,MF_POPUP,reinterpret_cast<UINT_PTR>(menu),label);
}
int run(HINSTANCE instance,int show,bool smoke) {
    auto app=std::make_unique<App>();
    SetProcessDPIAware();
    WNDCLASSEXW cls{sizeof(WNDCLASSEXW)};
    cls.hInstance=instance; cls.lpszClassName=windowClass; cls.lpfnWndProc=procedure;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    const auto icon=MAKEINTRESOURCEW(IDI_FLO_EMU);
    cls.hIcon=LoadIconW(instance,icon);
    cls.hIconSm=static_cast<HICON>(LoadImageW(instance,icon,IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    if (smoke && (!cls.hIcon || !cls.hIconSm)) return 8;
    if (!RegisterClassExW(&cls)) throw std::runtime_error("Impossibile registrare la finestra");
    app->menu=CreateMenu();
    addMenu(app->menu,L"&Avvio",{{Demo,L"Demo Tramonto"},{Rom,L"Apri ROM..."},{RomPair,L"Apri due chip ROM..."},
        {Basic128,L"BASIC 128"},{Basic10,L"BASIC 1.0"},{Restart,L"Riavvia"},{LoadBin,L"Carica BIN a $3000..."},
        {RememberRom,L"Ricorda ROM"},{ForgetRom,L"Dimentica ROM"},{NewWindow,L"Nuova finestra"},
        {External,L"Avvia DCMOTO esterno..."},{Quit,L"Esci"}});
    addMenu(app->menu,L"&Cassetta",{{MountTape,L"Inserisci K7 / K5 / WAV..."},{RunTape,L"Avvia BIN da cassetta..."},
        {AutoTape,L"Avvia nastro in BASIC 1.0"},{Play,L"Riproduci"},{Stop,L"Ferma"},{Rewind,L"Riavvolgi"},
        {RecordTape,L"Registra cassetta"},{ExportTape,L"Esporta K7..."},{ExportWav,L"Esporta WAV..."}});
    addMenu(app->menu,L"&Supporti",{{Cart,L"Inserisci cartuccia..."},{Flash,L"BigRom (flash)..."},{BigCpu,L"BigRom (CPU)..."},
        {OpenDisk,L"Inserisci floppy FD / SAP..."},{ExportDisk,L"Esporta floppy..."},{NewDisk,L"Crea floppy vuoto..."},
        {Directory,L"DIR (dal BASIC)"},{Eject,L"Espelli supporti"}});
    addMenu(app->menu,L"S&tati",{{SaveState,L"Salva stato..."},{SaveEncrypted,L"Salva con password..."},{LoadState,L"Carica stato..."},
        {QuickSave,L"Salva in memoria\tF9"},{QuickLoad,L"Ripristina dalla memoria\tF10"},
        {RecentStateSave,L"Salva stato locale"},{RecentStateLoad,L"Ripristina stato locale"},
        {Back5,L"Indietro di 5 fotogrammi"},{Back50,L"Indietro di 1 secondo"}});
    addMenu(app->menu,L"&Visualizza",{{Pause,L"Pausa\tPause"},{StepFrame,L"Avanza di un fotogramma"},
        {Fullscreen,L"Schermo intero\tF11"},{ToggleAudio,L"Audio"},{ToggleCrt,L"Filtro CRT"},
        {OutputSettings,L"Regolazioni video e audio..."},{Screenshot,L"Cattura PNG..."},
        {RecordGif,L"Registra GIF..."},{RecordWebm,L"Registra WebM..."},{StopVideo,L"Termina registrazione video"}});
    addMenu(app->menu,L"S&trumenti",{{Keypad,L"Tastiera e joystick virtuali"},{Labs,L"Laboratori"},
        {Debug,L"Debugger 6809E\tF12"},{Paste,L"Incolla testo\tCtrl+V"},{KeyboardJoy,L"Joystick con frecce e spazio"},
        {Pad1Settings,L"Gamepad fisico: porta 1..."},{Pad2Settings,L"Gamepad fisico: porta 2..."}});
    addMenu(app->menu,L"&Demo",{{Demo0,L"Modo 0"},{Demo33,L"Modo 33"},{Demo36,L"Modo 36"},{Demo37,L"Modo 37"},
        {Demo38,L"Modo 38"},{Demo42,L"Modo 42"},{Demo123,L"Modo 123: Tramonto"},
        {Diagnostic,L"Avvia ROM diagnostica"},{ExportDiag,L"Esporta ROM diagnostica..."},{ExampleTape,L"Crea K7 di prova..."}});
    app->window=CreateWindowExW(0,windowClass,title,WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,960,640,nullptr,app->menu,instance,app.get());
    if (!app->window) throw std::runtime_error("Impossibile creare la finestra");
    ShowWindow(app->window,smoke?SW_SHOWNOACTIVATE:show);
    if(!smoke) app->restoreRomBookmark();
    app->frame();
    struct Timer { Timer(){timeBeginPeriod(1);} ~Timer(){timeEndPeriod(1);} } timer;
    auto due=Clock::now();
    int painted=0;
    for (;;) {
        MSG msg;
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if (msg.message==WM_QUIT) return static_cast<int>(msg.wParam);
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        auto now=Clock::now();
        if (now>=due) {
            if (!app->paused && !app->dialog && !IsIconic(app->window)) {
                try { app->runFrame(); }
                catch (const std::exception& ex) {
                    if (smoke) return 3;
                    runAction(*app,Pause);
                    MessageBoxA(app->window,ex.what(),"Flo-EMU",MB_ICONWARNING|MB_OK);
                }
                app->frame();
                if (smoke && ++painted>=8) {
                    const auto pc=app->machine.cpu.pc;
                    const auto state=flo::encodeState(app->machine);
                    app->machine.cpu.pc^=1;
                    flo::decodeState(app->machine,state);
                    if (app->machine.cpu.pc!=pc) return 4;
                    const auto protectedState=flo::encodeState(app->machine,"CI-Flo-EMU");
                    app->machine.cpu.pc^=1;
                    flo::decodeState(app->machine,protectedState,"CI-Flo-EMU");
                    if (app->machine.cpu.pc!=pc || !flo::smokeTestDebugger(app->window) ||
                        !flo::smokeTestLabs(app->window) || !flo::testDesktopTools()) return 4;
                    if(app->paintCount<8 || app->bufferedCount<8) return 7;
                    const auto beforeCrt=app->bufferedCount;
                    app->crtOn=true;
                    app->frame();
                    if(app->bufferedCount<=beforeCrt || app->bitmap.bmiHeader.biHeight!=-400) return 7;
                    app->crtOn=false;
                    const auto previousWidth=app->paintBuffer.width;
                    const auto buffered=app->bufferedCount;
                    if (!SetWindowPos(app->window,nullptr,0,0,720,520,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)) return 7;
                    app->frame();
                    RECT resized{};
                    GetClientRect(app->window,&resized);
                    if (app->bufferedCount<=buffered || app->paintBuffer.width==previousWidth ||
                        app->paintBuffer.width!=resized.right || app->paintBuffer.height!=resized.bottom) return 7;
                    const bool audioOpened=app->speaker.open();
                    if (app->speaker.active()!=audioOpened) return 5;
                    if (audioOpened) app->runFrame();
                    app->speaker.flush();
                    app->speaker.close();
                    if (app->speaker.active()) return 5;
                    DestroyWindow(app->window);
                    return flo::selfTest();
                }
            }
            due+=period;
            if (due<=now) due=now+period;
        }
        const auto wait=std::chrono::ceil<std::chrono::milliseconds>(due-Clock::now());
        MsgWaitForMultipleObjectsEx(0,nullptr,static_cast<DWORD>(std::max<long long>(0,wait.count())),
                                    QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command,int show) {
    const bool smoke=std::wstring(command)==L"--smoke-test";
    try { return run(instance,show,smoke); }
    catch (const std::exception& e) {
        if (!smoke) MessageBoxA(nullptr,e.what(),"Flo-EMU",MB_ICONERROR|MB_OK);
        return 2;
    }
}

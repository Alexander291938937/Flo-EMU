#include "machine.hpp"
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
#include <stdexcept>
#include <string>
#include <utility>
namespace {
using Clock=std::chrono::steady_clock;
constexpr auto period=std::chrono::microseconds(19968);
constexpr wchar_t windowClass[]=L"FloEMU.Native";
constexpr wchar_t title[]=L"Flo-EMU | PC128 | Anteprima C++";
enum Command { Demo=100, Rom, Basic128, Basic10, LoadBin, MountTape, RunTape, Play,
    Stop, Rewind, Cart, Flash, BigCpu, OpenDisk, ExportDisk, Eject, Pause,
    Fullscreen, Debug, Quit };
struct App {
    flo::Machine machine;
    std::vector<std::uint32_t> pixels=std::vector<std::uint32_t>(640*200);
    BITMAPINFO bitmap{};
    HWND window{};
    HMENU menu{};
    WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
    bool paused{}, full{}, dialog{};
    App() {
        bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth=640;
        bitmap.bmiHeader.biHeight=-200;
        bitmap.bmiHeader.biPlanes=1;
        bitmap.bmiHeader.biBitCount=32;
        bitmap.bmiHeader.biCompression=BI_RGB;
    }
    void modal(bool active) {
        dialog=active;
        machine.bus.keys.fill(0);
        machine.bus.directions=machine.bus.buttons=255;
    }
    void frame() {
        machine.render(pixels.data());
        InvalidateRect(window,nullptr,FALSE);
        UpdateWindow(window);
    }
    void paint() const {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(window,&ps);
        RECT r{};
        GetClientRect(window,&r);
        const int sw=r.right, sh=r.bottom;
        if (sw>0 && sh>0) {
            FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            const int w=std::min(sw,sh*16/10), h=std::min(sh,sw*10/16);
            SetStretchBltMode(dc,COLORONCOLOR);
            StretchDIBits(dc,(sw-w)/2,(sh-h)/2,w,h,0,0,640,200,pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
        }
        EndPaint(window,&ps);
    }
    std::filesystem::path choose(const wchar_t* filter,bool save=false) {
        wchar_t file[4096]{};
        OPENFILENAMEW p{};
        p.lStructSize=sizeof p; p.hwndOwner=window; p.lpstrFilter=filter;
        p.lpstrFile=file; p.nMaxFile=4096;
        p.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        p.lpstrDefExt=save?L"fd":nullptr;
        if (save?GetSaveFileNameW(&p):GetOpenFileNameW(&p)) return file;
        return {};
    }
    void cleanDisk() const {
        if (machine.bus.disk && machine.bus.disk->dirty)
            throw std::runtime_error("Esporta prima il floppy modificato.");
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
        for (int r=0;r<9;++r) for (int c=0;c<8;++c)
            if (contacts[r][c] && WPARAM(contacts[r][c])==vk) {
                if (down) machine.bus.keys[r]|=1<<c; else machine.bus.keys[r]&=~(1<<c);
            }
        const int mask=vk==VK_NUMPAD8?1:vk==VK_NUMPAD2?2:vk==VK_NUMPAD4?4:vk==VK_NUMPAD6?8:0;
        if (down) machine.bus.directions&=~mask; else machine.bus.directions|=mask;
        if (vk==VK_NUMPAD0) {
            if (down) machine.bus.buttons&=~64; else machine.bus.buttons|=64;
        }
    }
    void basic(int button) {
        auto& m=machine;
        if (m.bus.firmware.empty()) throw std::runtime_error("Apri prima una ROM.");
        cleanDisk();
        auto disk=std::move(m.bus.disk);
        auto cart=std::move(m.bus.cartridge);
        auto wave=std::move(m.bus.wave);
        m.reset(m.bus.firmware,m.bus.model);
        m.bus.disk=std::move(disk); m.bus.cartridge=std::move(cart); m.bus.wave=std::move(wave);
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
    void action(int id) {
        auto& m=machine;
        switch(id) {
        case Quit: SendMessageW(window,WM_CLOSE,0,0); return;
        case Demo: cleanDisk(); m.reset(); break;
        case Rom: {
            auto path=choose(L"Firmware MO (*.rom;*.bin)\0*.rom;*.bin\0Tutti i file\0*.*\0");
            if (path.empty()) break;
            auto data=flo::readFile(path,65536);
            const auto sha=digest(data);
            auto model=flo::Model::pc128;
            if (sha=="0971e6e33c2ec6547424323bfcf9467182edd751caa4f8818d387cc80b3bdb2d") model=flo::Model::mo5nr;
            else if (sha=="0260b41a21339eec156a941f6b24826891060c8b6402fcb66a4004d49138d8db" ||
                     sha=="9d387585f1df53207bafb7926053d3e541b8b8cc38aacab8fece92bc99ac95dd" ||
                     sha=="357135a8804f97148fcf30e6ea96c800005570bb0c6906b40d15ca9e30e4fc9b") model=flo::Model::mo6;
            else if (sha!="73bd613fe171d6486a1a0ae50d526a643c0201a904081d215cd4646876a0e038")
                throw std::runtime_error("ROM PC128, MO6 o MO5NR non riconosciuta.");
            cleanDisk(); m.reset(std::move(data),model);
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
            auto path=choose(L"Cassetta MO (*.k7;*.k5)\0*.k7;*.k5\0");
            if (!path.empty()) m.loadTape(flo::readFile(path,1000000),id==RunTape);
            break;
        }
        case Play:
            if (m.bus.wave.empty()) throw std::runtime_error("Nessuna cassetta inserita.");
            m.bus.playing=true; break;
        case Stop: m.bus.playing=false; break;
        case Rewind: m.bus.playing=false; m.bus.position=0; break;
        case Cart: case Flash: case BigCpu: {
            auto path=choose(L"Cartuccia (*.rom;*.bin;*.m7)\0*.rom;*.bin;*.m7\0Tutti i file\0*.*\0");
            if (!path.empty()) {
                flo::Cartridge cart(flo::readFile(path,524288),id==Cart?flo::CartKind::standard:
                                    id==Flash?flo::CartKind::flash:flo::CartKind::cpu);
                m.bus.cartridge=std::move(cart); m.bus.sys2&=~32;
            }
            break;
        }
        case OpenDisk: {
            cleanDisk();
            auto path=choose(L"Floppy (*.fd;*.sap)\0*.fd;*.sap\0");
            if (path.empty()) break;
            auto fw=choose(L"Firmware CD90-640 (*.rom)\0*.rom\0");
            if (fw.empty()) break;
            auto control=flo::readFile(fw,4096);
            if (digest(control)!="742cf0541e5caf683a8cc8609632b1fd1b2db58c55998b02f165c374447a3e2b")
                throw std::runtime_error("Controller CD90-640 non riconosciuto.");
            m.bus.disk.emplace(flo::readFile(path,1400000),std::move(control),true);
            break;
        }
        case ExportDisk: {
            if (!m.bus.disk) throw std::runtime_error("Nessun floppy inserito.");
            auto path=choose(L"Floppy (*.fd)\0*.fd\0",true);
            if (path.empty()) break;
            auto& data=m.bus.disk->data;
            std::ofstream out(path,std::ios::binary);
            if (!out.write(reinterpret_cast<const char*>(data.data()),data.size()).flush())
                throw std::runtime_error("Impossibile scrivere il floppy.");
            m.bus.disk->dirty=false;
            break;
        }
        case Eject: cleanDisk(); m.bus.disk.reset(); m.bus.cart=0; m.bus.cartridge.reset();
                    m.bus.wave.clear(); m.bus.playing=false; m.bus.position=0; break;
        case Pause: paused=!paused; CheckMenuItem(menu,Pause,MF_BYCOMMAND|(paused?MF_CHECKED:MF_UNCHECKED)); break;
        case Fullscreen: fullscreen(); break;
        case Debug: {
            auto& c=m.cpu;
            wchar_t info[300]{};
            std::swprintf(info,300,L"PC %04X  A %02X  B %02X  CC %02X\nX %04X  Y %04X  U %04X  S %04X  DP %02X\nCicli %llu\nFotogrammi %llu",
                c.pc,c.a,c.b,c.cc,c.x,c.y,c.u,c.s,c.dp,
                static_cast<unsigned long long>(m.bus.cycles),static_cast<unsigned long long>(m.bus.frames));
            MessageBoxW(window,info,L"Registri 6809E",MB_OK|MB_ICONINFORMATION);
            break;
        }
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
        if (wp==VK_F11 || wp==VK_F12 || wp==VK_PAUSE || (wp==VK_ESCAPE && a->full)) {
            if (!(lp & (1L<<30))) runAction(*a,wp==VK_F12?Debug:wp==VK_PAUSE?Pause:Fullscreen);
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
        a->machine.bus.directions=a->machine.bus.buttons=255; return 0;
    case WM_CLOSE:
        if (a->machine.bus.disk && a->machine.bus.disk->dirty &&
            MessageBoxW(window,L"Uscire senza esportare il floppy modificato?",L"Flo-EMU",
                        MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return 0;
        DestroyWindow(window); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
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
    WNDCLASSW cls{};
    cls.hInstance=instance; cls.lpszClassName=windowClass; cls.lpfnWndProc=procedure;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    if (!RegisterClassW(&cls)) throw std::runtime_error("Impossibile registrare la finestra");
    app->menu=CreateMenu();
    addMenu(app->menu,L"&Avvio",{{Demo,L"Demo Tramonto"},{Rom,L"Apri ROM..."},{Basic128,L"BASIC 128"},
        {Basic10,L"BASIC 1.0"},{LoadBin,L"Carica BIN a $3000..."},{Quit,L"Esci"}});
    addMenu(app->menu,L"&Supporti",{{MountTape,L"Inserisci K7 / K5..."},{RunTape,L"Avvia BIN da K7..."},
        {Play,L"Riproduci cassetta"},{Stop,L"Ferma cassetta"},{Rewind,L"Riavvolgi cassetta"},
        {Cart,L"Inserisci cartuccia..."},{Flash,L"BigRom (flash)..."},{BigCpu,L"BigRom (CPU)..."},
        {OpenDisk,L"Inserisci floppy..."},{ExportDisk,L"Esporta floppy..."},{Eject,L"Espelli supporti"}});
    addMenu(app->menu,L"&Visualizza",{{Pause,L"Pausa\tPause"},{Fullscreen,L"Schermo intero\tF11"},
        {Debug,L"Registri 6809E\tF12"}});
    app->window=CreateWindowExW(0,windowClass,title,WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,960,640,nullptr,app->menu,instance,app.get());
    if (!app->window) throw std::runtime_error("Impossibile creare la finestra");
    ShowWindow(app->window,smoke?SW_SHOWNOACTIVATE:show);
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
                try { app->machine.runFrame(); }
                catch (const std::exception& ex) {
                    if (smoke) return 3;
                    runAction(*app,Pause);
                    MessageBoxA(app->window,ex.what(),"Flo-EMU",MB_ICONWARNING|MB_OK);
                }
                app->frame();
                if (smoke && ++painted>=8) { DestroyWindow(app->window); return flo::selfTest(); }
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

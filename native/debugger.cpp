#include "debugger.hpp"
#include "debug6809.hpp"
#include <algorithm>
#include <cwchar>
#include <memory>
#include <stdexcept>
#include <string>

namespace flo {
namespace {
constexpr wchar_t debuggerClass[]=L"FloEMU.Debugger.6809";
enum Id { Addr=101, Value, Read, Write, Step, Until, Follow, Registers, Memory,
          Disasm, Status, Close };
std::wstring hex(int value,int width) {
    wchar_t result[16]{};
    std::swprintf(result,16,L"%0*X",width,static_cast<unsigned>(value));
    return result;
}
int parseHex(HWND control,int max) {
    wchar_t text[64]{};
    GetWindowTextW(control,text,64);
    const wchar_t* p=text;
    while (*p==L' ' || *p==L'\t') ++p;
    if (*p==L'$') ++p;
    else if (p[0]==L'0' && (p[1]==L'x'||p[1]==L'X')) p+=2;
    int value=0,digits=0;
    for (;*p&&*p!=L' '&&*p!=L'\t';++p) {
        const int d=*p>=L'0'&&*p<=L'9'?*p-L'0':
                    *p>=L'a'&&*p<=L'f'?*p-L'a'+10:
                    *p>=L'A'&&*p<=L'F'?*p-L'A'+10:-1;
        if (d<0 || value>(max-d)/16)
            throw std::invalid_argument("Valore esadecimale fuori intervallo.");
        value=value*16+d; ++digits;
    }
    while (*p==L' '||*p==L'\t') ++p;
    if (!digits || *p) throw std::invalid_argument("Inserisci un valore esadecimale.");
    return value;
}
struct Controls {
    Machine& machine;
    HWND window{};
    bool good{}, ok{};
    int refreshAddress{};
    HFONT plain{}, mono{};
    explicit Controls(Machine& m):machine(m){}
    ~Controls() {
        if (plain) DeleteObject(plain);
        if (mono) DeleteObject(mono);
    }
    HWND get(int id) const { return GetDlgItem(window,id); }
    void set(int id,const std::wstring& value) const { SetWindowTextW(get(id),value.c_str()); }
    HWND child(const wchar_t* cls,const wchar_t* text,int x,int y,int w,int h,
               int id,DWORD style=0,DWORD ex=0,HFONT font=nullptr) {
        const auto instance=reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window,GWLP_HINSTANCE));
        HWND control=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);
        if (!control) throw std::runtime_error("Impossibile creare i controlli del debugger.");
        SendMessageW(control,WM_SETFONT,reinterpret_cast<WPARAM>(font?font:plain),FALSE);
        return control;
    }
    void build() {
        plain=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
                          CLEARTYPE_QUALITY,VARIABLE_PITCH,L"Segoe UI");
        mono=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
                         CLEARTYPE_QUALITY,FIXED_PITCH,L"Consolas");
        child(L"STATIC",L"Indirizzo esadecimale",12,13,150,20,0);
        child(L"EDIT",L"3000",165,9,66,26,Addr,WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE,mono);
        SendMessageW(get(Addr),EM_SETLIMITTEXT,8,0);
        child(L"STATIC",L"Byte",243,13,35,20,0);
        child(L"EDIT",L"00",283,9,47,26,Value,WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE,mono);
        SendMessageW(get(Value),EM_SETLIMITTEXT,6,0);
        child(L"BUTTON",L"Leggi",343,9,74,26,Read,WS_TABSTOP);
        child(L"BUTTON",L"Scrivi",425,9,74,26,Write,WS_TABSTOP);
        child(L"BUTTON",L"Passo",507,9,74,26,Step,WS_TABSTOP);
        child(L"BUTTON",L"Fino a PC",589,9,94,26,Until,WS_TABSTOP);
        child(L"BUTTON",L"Vai al PC",691,9,90,26,Follow,WS_TABSTOP);
        const auto edit=ES_MULTILINE|ES_READONLY|WS_TABSTOP|ES_NOHIDESEL;
        child(L"EDIT",L"",12,46,769,91,Registers,edit,WS_EX_CLIENTEDGE,mono);
        child(L"STATIC",L"Memoria (128 byte)",12,148,430,23,0);
        child(L"STATIC",L"Disassemblato dal PC",495,148,235,23,0);
        child(L"EDIT",L"",12,174,471,186,Memory,edit,WS_EX_CLIENTEDGE,mono);
        child(L"EDIT",L"",495,174,286,186,Disasm,edit,WS_EX_CLIENTEDGE,mono);
        child(L"STATIC",L"",12,378,665,25,Status);
        child(L"BUTTON",L"Chiudi",695,373,86,28,Close,WS_TABSTOP);
        refresh(0x3000);
        good=true;
    }
    void refresh(int address) {
        refreshAddress=address;
        const auto& c=machine.cpu;
        const auto& b=machine.bus;
        const wchar_t* mode=c.wait==Cpu::Wait::sync?L"SYNC":c.wait==Cpu::Wait::cwai?L"CWAI":L"attivo";
        std::wstring flags=L"EFHINZVC";
        for (int i=0;i<8;++i) if (!(c.cc&(128>>i))) flags[i]=L'-';
        std::wstring regs=L"PC="+hex(c.pc,4)+L"  S="+hex(c.s,4)+L"  U="+hex(c.u,4)+
            L"  X="+hex(c.x,4)+L"  Y="+hex(c.y,4)+
            L"\r\n A="+hex(c.a,2)+L"    B="+hex(c.b,2)+L"    D="+hex(c.d(),4)+
            L"  DP="+hex(c.dp,2)+L"   CC="+hex(c.cc,2)+L"   "+flags+
            L"\r\nCicli "+std::to_wstring(b.cycles)+L"  Fotogrammi "+std::to_wstring(b.frames)+
            L"  Stato "+mode+L"  IRQ "+((c.irq||b.irq())?L"1":L"0")+
            L"  FIRQ "+((c.firq||b.firq())?L"1":L"0")+L"  NMI "+(c.pendingNmi?L"1":L"0");
        set(Registers,regs);
        std::wstring memory;
        const int endpoint=std::min(address+128,65536);
        for (int i=address;i<endpoint;i+=16) {
            memory+=hex(i,4)+L"  ";
            for (int j=i;j<std::min(i+16,endpoint);++j) memory+=hex(machine.bus.peek(j),2)+L" ";
            memory+=L"\r\n";
        }
        set(Memory,memory);
        std::wstring listing;
        int pc=c.pc&65535;
        for (int i=0;i<8;++i) {
            const auto op=disassemble(machine.bus,pc);
            listing+=(i==0?L"> ":L"  ")+hex(pc,4)+L"  "+op.text+L"\r\n";
            pc=(pc+op.length)&65535;
        }
        set(Disasm,listing);
    }
    void command(int id) {
        if (id==Close || id==IDCANCEL) { DestroyWindow(window); return; }
        if (id<Read||id>Follow) return;
        try {
            ok=false;
            std::wstring status;
            // Keep stepping available even when the memory address field is invalid.
            int address=refreshAddress;
            if (id==Step) {
                const auto cycles=machine.bus.cycles;
                machine.cpu.step();
                status=L"Passo: "+std::to_wstring(machine.bus.cycles-cycles)+L" cicli.";
            } else if (id==Follow) {
                address=machine.cpu.pc;
                set(Addr,hex(address,4));
            } else {
                address=parseHex(get(Addr),65535);
                if (id==Write) {
                    machine.bus.write(address,parseHex(get(Value),255));
                    status=L"Byte scritto sul bus.";
                } else if (id==Until) {
                    const bool found=runToAddress(machine,address);
                    status=found?L"Indirizzo PC raggiunto.":L"Indirizzo non raggiunto in 100.000 passi.";
                } else set(Value,hex(machine.bus.peek(address),2));
            }
            refresh(address);
            set(Status,status);
            ok=true;
        } catch (const std::exception& e) {
            const std::string msg=e.what();
            set(Status,std::wstring(msg.begin(),msg.end()));
            try { refresh(refreshAddress); } catch (...) {}
        }
    }
};

LRESULT CALLBACK debuggerProcedure(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if (message==WM_NCCREATE) {
        const auto* params=reinterpret_cast<const CREATESTRUCTW*>(lp);
        auto* controls=static_cast<Controls*>(params->lpCreateParams);
        controls->window=window;
        SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(controls));
    }
    auto* c=reinterpret_cast<Controls*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    switch(message) {
    case WM_CREATE:
        try { c->build(); }
        catch (...) { return -1; }
        return 0;
    case WM_COMMAND:
        if(c && (HIWORD(wp)==BN_CLICKED || LOWORD(wp)==IDCANCEL)) c->command(LOWORD(wp));
        return 0;
    case WM_CLOSE: DestroyWindow(window); return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}

HWND buildWindow(HWND owner,Controls& controls) {
    const auto instance=GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize=sizeof(wc); wc.lpfnWndProc=debuggerProcedure; wc.hInstance=instance;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    wc.lpszClassName=debuggerClass;
    if (!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Impossibile registrare la finestra del debugger.");
    constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_POPUP;
    constexpr DWORD extended=WS_EX_DLGMODALFRAME|WS_EX_CONTROLPARENT;
    RECT rect{0,0,793,414};
    AdjustWindowRectEx(&rect,style,FALSE,extended);
    RECT ownerBounds{};
    GetWindowRect(owner,&ownerBounds);
    const int w=rect.right-rect.left,h=rect.bottom-rect.top;
    MONITORINFO monitor{sizeof(MONITORINFO)};
    if (!GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor))
        monitor.rcWork={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    const auto& work=monitor.rcWork;
    const LONG x=std::clamp((ownerBounds.right+ownerBounds.left-w)/2,work.left,std::max(work.left,work.right-w));
    const LONG y=std::clamp((ownerBounds.bottom+ownerBounds.top-h)/2,work.top,std::max(work.top,work.bottom-h));
    HWND dialog=CreateWindowExW(extended,debuggerClass,L"Flo-EMU | Debug Motorola 6809E",
        style,x,y,w,h,owner,nullptr,instance,&controls);
    if (!dialog || !controls.good) throw std::runtime_error("Impossibile aprire il debugger.");
    return dialog;
}
}

void openDebugger(HWND owner,Machine& machine) {
    Controls controls(machine);
    const auto dialog=buildWindow(owner,controls);
    const bool enabled=IsWindowEnabled(owner);
    if (enabled) EnableWindow(owner,FALSE);
    ShowWindow(dialog,SW_SHOW);
    SetFocus(controls.get(Addr));
    MSG msg{};
    int result=1;
    while (IsWindow(dialog) && (result=GetMessageW(&msg,nullptr,0,0))>0) {
        if (msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE &&
            (msg.hwnd==dialog || IsChild(dialog,msg.hwnd))) {
            DestroyWindow(dialog);
        } else if (!IsDialogMessageW(dialog,&msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (IsWindow(dialog)) DestroyWindow(dialog);
    if (enabled) { EnableWindow(owner,TRUE); SetActiveWindow(owner); }
    if (result==0) PostQuitMessage(static_cast<int>(msg.wParam));
}
bool smokeTestDebugger(HWND owner) {
    if (!testDebuggerCore()) return false;
    auto machine=std::make_unique<Machine>();
    Controls controls(*machine);
    machine->loadProgram({0x86,0x2a,0x12,0x12},0x3000);
    const auto dialog=buildWindow(owner,controls);
    auto click=[&](int id){ SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),
                                           reinterpret_cast<LPARAM>(controls.get(id))); };
    bool pass=controls.get(Registers)&&controls.get(Memory)&&controls.get(Disasm);
    click(Step);
    pass=pass&&controls.ok&&machine->cpu.a==42&&machine->cpu.pc==0x3002;
    controls.set(Addr,L"3004");
    click(Until);
    pass=pass&&controls.ok&&machine->cpu.pc==0x3004;
    controls.set(Addr,L"3001");
    controls.set(Value,L"16");
    click(Write);
    pass=pass&&controls.ok&&machine->bus.peek(0x3001)==22;
    const auto cycles=machine->bus.cycles;
    click(Read);
    pass=pass&&controls.ok&&machine->bus.cycles==cycles;
    click(Close);
    return pass&&!IsWindow(dialog);
}
}

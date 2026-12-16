#include "labs_win.hpp"
#include "labs_core.hpp"
#include <algorithm>
#include <array>
#include <bitset>
#include <cwchar>
#include <memory>
#include <stdexcept>
#include <string>

namespace flo {
namespace {
constexpr wchar_t windowClass[]=L"FloEMU.Labs";
constexpr wchar_t labsProp[]=L"FloEMU.LabWindow";
constexpr wchar_t keysProp[]=L"FloEMU.KeyboardWindow";
constexpr wchar_t procProp[]=L"FloEMU.KeyboardButtonProc";
constexpr int selector=1200, address=1201, page=1202, plane=1203, value=1204,
    find=1205, choose=1206, text=1207, action=1210, keyId=1400, joyId=1500;
constexpr UINT_PTR refreshInput=1;
constexpr int width=785,height=473;
enum class Kind { labs, keys };
enum Panel { memoryPanel, ioPanel, matrixPanel, busPanel, cpuPanel };

std::wstring hex(int v,int width) {
    wchar_t result[16]{};
    std::swprintf(result,16,L"%0*X",width,static_cast<unsigned>(v));
    return result;
}
int parse(HWND widget,int base,int max) {
    wchar_t str[64]{};
    GetWindowTextW(widget,str,64);
    const wchar_t* p=str;
    while (*p==L' '||*p==L'\t') ++p;
    if(base==16) {
        if(*p==L'$') ++p;
        else if(p[0]==L'0'&&(p[1]==L'x'||p[1]==L'X')) p+=2;
    }
    int result=0,n=0;
    for (;*p&&*p!=L' '&&*p!=L'\t';++p) {
        const int d=*p>=L'0'&&*p<=L'9'?*p-L'0':
                    *p>=L'a'&&*p<=L'f'?*p-L'a'+10:
                    *p>=L'A'&&*p<=L'F'?*p-L'A'+10:-1;
        if(d<0||d>=base||result>(max-d)/base) throw std::invalid_argument("Valore non valido.");
        result=result*base+d;
        ++n;
    }
    while(*p==L' '||*p==L'\t') ++p;
    if(!n||*p) throw std::invalid_argument("Valore non valido.");
    return result;
}
const wchar_t* modelName(Model model) {
    return model==Model::pc128?L"PC128":model==Model::mo6?L"MO6":L"MO5NR";
}
LRESULT CALLBACK mouseButton(HWND,UINT,WPARAM,LPARAM);
struct Tool {
    HWND owner{}, hwnd{}, held{};
    Machine& machine;
    Kind kind;
    Model model;
    bool managed{}, heldRelease{};
    ULONGLONG downAt{};
    HFONT font{}, mono{};
    Panel section{memoryPanel};
    std::vector<HWND> contents;
    lab::BusLab busLab;
    lab::CpuLab cpuLab;
    Tool(HWND o,Machine& m,Kind k):owner(o),machine(m),kind(k),model(m.bus.model){}
    ~Tool() { if(font) DeleteObject(font); if(mono) DeleteObject(mono); }
    const wchar_t* property() const { return kind==Kind::labs?labsProp:keysProp; }
    HWND get(int id) const { return GetDlgItem(hwnd,id); }
    void set(int id,const std::wstring& out) const { SetWindowTextW(get(id),out.c_str()); }
    HWND add(const wchar_t* cls,const std::wstring& name,int x,int y,int w,int h,int id=0,
             DWORD style=0,DWORD ext=0,bool dynamic=true,HFONT use=nullptr) {
        const auto ctrl=CreateWindowExW(ext,cls,name.c_str(),WS_CHILD|WS_VISIBLE|style,x,y,w,h,hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!ctrl) throw std::runtime_error("Impossibile creare i controlli del laboratorio.");
        if(dynamic) contents.push_back(ctrl);
        SendMessageW(ctrl,WM_SETFONT,reinterpret_cast<WPARAM>(use?use:font),FALSE);
        return ctrl;
    }
    void label(const std::wstring& name,int x,int y,int w) { add(L"STATIC",name,x,y,w,23); }
    void edit(const std::wstring& seed,int id,int x,int y,int w) {
        const auto ctrl=add(L"EDIT",seed,x,y,w,27,id,ES_AUTOHSCROLL|WS_TABSTOP,WS_EX_CLIENTEDGE,true,mono);
        SendMessageW(ctrl,EM_SETLIMITTEXT,12,0);
    }
    HWND button(const std::wstring& name,int id,int x,int y,int w,int h=28) {
        return add(L"BUTTON",name,x,y,w,h,id,WS_TABSTOP);
    }
    HWND combo(int id,int x,int y,int w,bool dynamic=true) {
        return add(L"COMBOBOX",L"",x,y,w,250,id,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,0,dynamic);
    }
    void comboItem(HWND ctrl,const std::wstring& name) {
        SendMessageW(ctrl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
    }
    void select(int id,int n) const { SendMessageW(get(id),CB_SETCURSEL,n,0); }
    int selected(int id) const { return static_cast<int>(SendMessageW(get(id),CB_GETCURSEL,0,0)); }
    void output(int y,int h,bool code=false) {
        add(L"EDIT",L"",12,y,758,h,text,ES_READONLY|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,
            WS_EX_CLIENTEDGE,true,code?mono:font);
    }
    void build() {
        font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
                          CLEARTYPE_QUALITY,VARIABLE_PITCH,L"Segoe UI");
        mono=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
                          CLEARTYPE_QUALITY,FIXED_PITCH,L"Consolas");
        if(kind==Kind::keys) {
            keys();
            SetTimer(hwnd,refreshInput,20,nullptr);
            return;
        }
        const auto tabs=combo(selector,12,12,225,false);
        for (auto name:{L"Memoria",L"Registri I/O",L"Matrice tasti",L"Bus",L"CPU"}) comboItem(tabs,name);
        select(selector,0);
        SetWindowTextW(hwnd,L"Flo-EMU | Laboratorio");
        panel(memoryPanel);
    }
    void eraseContents() {
        for(auto control:contents) DestroyWindow(control);
        contents.clear();
    }
    void hook(HWND key) {
        const auto prev=reinterpret_cast<WNDPROC>(GetWindowLongPtrW(key,GWLP_WNDPROC));
        SetPropW(key,procProp,reinterpret_cast<HANDLE>(prev));
        SetWindowLongPtrW(key,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(mouseButton));
    }
    void matrix(int top,bool live) {
        for(int r=0;r<9;++r) for(int col=0;col<8;++col) if(const auto* name=lab::contact(model,r,col)) {
            const auto key=button(name,keyId+r*8+col,12+95*col,top+34*r,91,31);
            if(live) hook(key);
        }
    }
    void matrixStatus(int num) {
        const int r=num/8,col=num%8;
        set(text,L"Riga "+std::to_wstring(r)+L"    Colonna "+std::to_wstring(col)+L"    PA3 = "+
                 std::to_wstring(r!=8)+L"    PB6..PB1 = $"+hex((col<<4)|((r&7)<<1),2)+L"    PB7 attivo basso");
    }
    void keys() {
        eraseContents();
        SetWindowTextW(hwnd,(std::wstring(L"Flo-EMU | Tastiera e joystick | ")+modelName(model)).c_str());
        label(L"Tieni premuto un tasto o un comando joystick con il mouse.",12,10,750);
        matrix(42,true);
        const auto joy=L"Joystick, porta 1:";
        label(joy,12,379,135);
        constexpr const wchar_t* labels[]={L"Su",L"Gi\u00f9",L"Sinistra",L"Destra",L"A",L"B"};
        for (int i=0;i<6;++i) hook(button(labels[i],joyId+i,150+i*103,373,96,32));
        output(419,42);
        matrixStatus(3*8+5);
    }
    void input(int id,bool pressed) {
        auto& b=machine.bus;
        if(id>=keyId&&id<keyId+72) {
            const int pos=id-keyId;
            if(pressed) b.keys[pos/8]|=1<<(pos%8); else b.keys[pos/8]&=~(1<<(pos%8));
            if(pressed) matrixStatus(pos);
        }
    }
    void release() {
        if(!held) return;
        const HWND old=held;
        held=nullptr;
        heldRelease=false;
        input(GetDlgCtrlID(old),false);
        if(IsWindow(old)) SendMessageW(old,BM_SETSTATE,FALSE,0);
    }
    void keyDown(HWND key) {
        release();
        held=key;
        heldRelease=false;
        downAt=GetTickCount64();
        input(GetDlgCtrlID(key),true);
        SetCapture(key);
        SendMessageW(key,BM_SETSTATE,TRUE,0);
    }
    void keyUp(HWND key) {
        if(held!=key) return;
        heldRelease=true;
        if(GetCapture()==key) ReleaseCapture();
        if(GetTickCount64()-downAt>=60) release();
    }
    void timer() {
        if(held && heldRelease && GetTickCount64()-downAt>=60) release();
        if(model!=machine.bus.model) {
            release(); model=machine.bus.model;
            if(kind==Kind::keys) keys(); else if(section==matrixPanel) panel(matrixPanel);
        }
    }
    void memory() {
        label(L"Indirizzo HEX",12,59,108); edit(L"6000",address,122,53,76);
        label(L"Pagina RAM",213,59,92); edit(L"2",page,308,53,47);
        label(L"Piano video",370,59,100); edit(L"0",plane,474,53,47);
        button(L"Cerca",find,542,53,112);
        const auto regions=combo(choose,12,93,460);
        for (const auto& r:lab::regions) comboItem(regions,L"$"+hex(r.first,4)+L" - $"+hex(r.last,4)+L"   "+r.name);
        select(choose,2);
        output(135,326);
        showMemory();
    }
    void showMemory() {
        const int addr=parse(get(address),16,65535), bank=parse(get(page),10,7), video=parse(get(plane),10,1);
        for (int i=0;i<8;++i) {
            const auto& r=lab::regions[i];
            if(addr<r.first||addr>r.last) continue;
            select(choose,i);
            std::wstring out=std::wstring(r.name)+L"\r\n\r\n"+r.detail;
            if(addr<0xA000) out+=L"\r\n\r\nRAM fisica $"+hex(lab::physicalRam(addr,bank,video),5);
            for (const auto& n:lab::registers) if(n.address==addr)
                out+=L"\r\n\r\n"+std::wstring(n.name)+L"\r\nLettura: "+n.read+L"\r\nScrittura: "+n.write;
            set(text,out);
            break;
        }
    }
    void io() {
        const auto group=combo(choose,12,55,430);
        for (const auto& n:lab::registers) comboItem(group,L"$"+hex(n.address,4)+L"  "+n.name);
        select(choose,9);
        output(98,363);
        showIo(9);
    }
    void showIo(int index) {
        if(index<0||index>=17) return;
        const auto& n=lab::registers[index];
        set(text,L"$"+hex(n.address,4)+L"  "+n.name+L"\r\n\r\nLettura\r\n"+n.read+
            L"\r\n\r\nScrittura\r\n"+n.write);
    }
    void bus() {
        const auto lesson=combo(choose,12,54,170);
        for(auto name:lab::busNames) comboItem(lesson,name);
        select(choose,0);
        label(L"Indirizzo HEX",203,60,106); edit(L"",address,315,54,70);
        label(L"Byte HEX",398,60,80); edit(L"",value,480,54,65);
        button(L"Ispeziona",action,12,92,109);
        button(L"Leggi",action+1,131,92,95);
        button(L"Scrivi",action+2,236,92,95);
        output(133,328,true);
        prepareBus(0);
    }
    void prepareBus(int lesson) {
        busLab.prepare(lesson);
        set(address,hex(busLab.address,4)); set(value,hex(busLab.value,2));
        showBus();
    }
    void showBus() {
        auto& b=busLab.bus;
        std::wstring out=std::wstring(busLab.guide)+L"\r\n\r\nBanco "+
            (b.cartridge?std::to_wstring(b.cartridge->bank):L"-")+L"    Indice palette "+
            std::to_wstring(b.index)+L"    Pagina "+std::to_wstring(b.page)+
            L"    $6000 = $"+hex(b.peek(0x6000),2)+L"    PB7 = "+std::to_wstring(b.peek(0xA7C1)>>7)+
            L"\r\n\r\nCicli     Operazione    Indirizzo   Byte\r\n";
        for(const auto& row:busLab.history) out+=row+L"\r\n";
        set(text,out);
    }
    void cpu() {
        const auto lesson=combo(choose,12,54,151);
        for(auto name:lab::cpuNames) comboItem(lesson,name);
        select(choose,1);
        button(L"Passo",action,179,54,85);
        button(L"Esegui",action+1,274,54,85);
        button(L"Reset",action+2,369,54,85);
        output(98,363,true);
        cpuLab.load(1);
        showCpu();
    }
    void showCpu() {
        auto& c=cpuLab.cpu;
        auto& b=cpuLab.bus;
        std::wstring out;
        const wchar_t* note=L"Fine della prova";
        for(const auto& n:cpuLab.lines) {
            const bool current=n.address==c.pc;
            out+=(current?L"> $":L"  $")+hex(n.address,4)+L"  "+n.mnemonic+L"\r\n";
            if(current) note=n.note;
        }
        const std::bitset<8> flags(c.cc);
        out+=L"\r\n"+std::wstring(note)+L"\r\n\r\nPC="+hex(c.pc,4)+L"   A="+hex(c.a,2)+
            L" B="+hex(c.b,2)+L" X="+hex(c.x,4)+L" S="+hex(c.s,4)+L" CC="+
            flags.to_string<wchar_t>()+L"   Cicli="+std::to_wstring(b.cycles)+
            L"\r\nRAM $2100 = $"+hex(b.peek(0x2100),2)+L"    BGR 5 = $"+
            hex(b.palette[11],1)+hex(b.palette[10],2)+L"    Indice = $"+hex(b.index,2);
        set(text,out);
    }
    void panel(Panel next) {
        eraseContents();
        section=next;
        switch(next) {
        case memoryPanel: memory(); break;
        case ioPanel: io(); break;
        case matrixPanel: model=machine.bus.model; matrix(56,false); output(377,84); matrixStatus(3*8+5); break;
        case busPanel: bus(); break;
        case cpuPanel: cpu(); break;
        }
    }
    void command(int id,int event) {
        try {
            if(kind==Kind::keys) {
                if((id>=keyId&&id<keyId+72)||(id>=joyId&&id<joyId+6)) {
                    // For a button activated via keyboard, emulate a bounded pulse.
                    if(event==BN_CLICKED&&!held) {
                        held=get(id); heldRelease=true; downAt=GetTickCount64();
                        input(id,true);
                    }
                }
                return;
            }
            if(id==selector&&event==CBN_SELCHANGE) {
                const int next=selected(selector);
                if(next>=0&&next<5) panel(static_cast<Panel>(next));
            } else if(id==choose&&event==CBN_SELCHANGE) {
                const int index=selected(choose);
                if(index<0) return;
                if(section==memoryPanel) { set(address,hex(lab::regions[index].first,4)); showMemory(); }
                else if(section==ioPanel) showIo(index);
                else if(section==busPanel) prepareBus(index);
                else if(section==cpuPanel) { cpuLab.load(index); showCpu(); }
            } else if(event==BN_CLICKED) {
                if(section==memoryPanel&&id==find) showMemory();
                else if(section==matrixPanel&&id>=keyId&&id<keyId+72) matrixStatus(id-keyId);
                else if(section==busPanel&&id>=action&&id<=action+2) {
                    const int a=parse(get(address),16,65535), kind=id-action;
                    const int d=kind==2?parse(get(value),16,255):0;
                    busLab.action(kind,a,d); showBus();
                } else if(section==cpuPanel&&id>=action&&id<=action+2) {
                    if(id==action+2) cpuLab.load(cpuLab.lesson); else cpuLab.run(id==action?1:100);
                    showCpu();
                }
            }
        } catch(const std::exception& e) {
            const std::string msg=e.what();
            set(text,std::wstring(msg.begin(),msg.end()));
        }
    }
};
Tool* from(HWND hwnd) { return reinterpret_cast<Tool*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA)); }
LRESULT CALLBACK mouseButton(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* tool=from(GetParent(hwnd));
    const auto orig=reinterpret_cast<WNDPROC>(GetPropW(hwnd,procProp));
    if(tool&&orig) switch(msg) {
        case WM_LBUTTONDOWN: tool->keyDown(hwnd); return 0;
        case WM_LBUTTONUP: tool->keyUp(hwnd); return 0;
        case WM_CAPTURECHANGED: {
            if(tool->held==hwnd&&!tool->heldRelease) tool->release();
            return 0;
        }
    }
    if(msg==WM_NCDESTROY) RemovePropW(hwnd,procProp);
    return orig?CallWindowProcW(orig,hwnd,msg,wp,lp):DefWindowProcW(hwnd,msg,wp,lp);
}
LRESULT CALLBACK procedure(HWND wnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_NCCREATE) {
        auto* tool=static_cast<Tool*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        tool->hwnd=wnd;
        SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(tool));
    }
    auto* t=from(wnd);
    if(!t) return DefWindowProcW(wnd,msg,wp,lp);
    switch(msg) {
    case WM_CREATE: try { t->build(); } catch (...) { return -1; } return 0;
    case WM_COMMAND: t->command(LOWORD(wp),HIWORD(wp)); return 0;
    case WM_TIMER: if(wp==refreshInput) t->timer(); return 0;
    case WM_ACTIVATE: if(LOWORD(wp)==WA_INACTIVE&&t->kind==Kind::keys) t->release(); return 0;
    case WM_CLOSE: DestroyWindow(wnd); return 0;
    case WM_DESTROY: t->release(); if(t->kind==Kind::keys) KillTimer(wnd,refreshInput); return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(wnd,GWLP_USERDATA,0);
        if(t->managed) { RemovePropW(t->owner,t->property()); delete t; }
        break;
    }
    return DefWindowProcW(wnd,msg,wp,lp);
}
HWND open(HWND owner,Machine& machine,Kind kind,bool show) {
    const auto prop=kind==Kind::labs?labsProp:keysProp;
    if(show) if(auto live=static_cast<HWND>(GetPropW(owner,prop))) {
        if(IsIconic(live)) ShowWindow(live,SW_RESTORE);
        SetForegroundWindow(live);
        return live;
    }
    WNDCLASSEXW wc{};
    wc.cbSize=sizeof(wc); wc.lpfnWndProc=procedure; wc.hInstance=GetModuleHandleW(nullptr);
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    wc.lpszClassName=windowClass;
    if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Impossibile registrare i laboratori.");
    auto tool=std::make_unique<Tool>(owner,machine,kind);
    constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_POPUP;
    constexpr DWORD ext=WS_EX_TOOLWINDOW|WS_EX_CONTROLPARENT;
    RECT bounds{0,0,width,height};
    AdjustWindowRectEx(&bounds,style,FALSE,ext);
    RECT ownerBounds{};
    GetWindowRect(owner,&ownerBounds);
    const int w=bounds.right-bounds.left,h=bounds.bottom-bounds.top;
    MONITORINFO info{}; info.cbSize=sizeof(info);
    if(!GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&info))
        info.rcWork={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    const auto& work=info.rcWork;
    const auto x=std::clamp((ownerBounds.right+ownerBounds.left-w)/2,work.left,std::max(work.left,work.right-w));
    const auto y=std::clamp((ownerBounds.bottom+ownerBounds.top-h)/2,work.top,std::max(work.top,work.bottom-h));
    HWND hwnd=CreateWindowExW(ext,windowClass,L"Flo-EMU",style,x,y,w,h,owner,nullptr,wc.hInstance,tool.get());
    if(!hwnd) throw std::runtime_error("Impossibile aprire gli strumenti.");
    if(!SetPropW(owner,prop,hwnd)) {
        DestroyWindow(hwnd);
        throw std::runtime_error("Impossibile registrare la finestra degli strumenti.");
    }
    tool.release()->managed=true;
    if(show) ShowWindow(hwnd,SW_SHOW);
    return hwnd;
}
}
void openLabs(HWND owner,Machine& machine) { open(owner,machine,Kind::labs,true); }
void openVirtualKeyboard(HWND owner,Machine& machine) { open(owner,machine,Kind::keys,true); }
void closeTools(HWND owner) noexcept {
    for(auto prop:{labsProp,keysProp})
        if(auto wnd=static_cast<HWND>(GetPropW(owner,prop))) DestroyWindow(wnd);
}
void mergeVirtualJoystick(HWND owner,int& directions,int& buttons) noexcept {
    const auto window=static_cast<HWND>(GetPropW(owner,keysProp));
    const auto* t=window?from(window):nullptr;
    if (!t || !t->held) return;
    const int id=GetDlgCtrlID(t->held);
    if(id>=joyId&&id<joyId+4) directions&=~(1<<(id-joyId));
    else if(id==joyId+4) buttons&=~64;
    else if(id==joyId+5) buttons&=~4;
}
bool smokeTestLabs(HWND owner) {
    if(!lab::verifyLabs()) return false;
    auto machine=std::make_unique<Machine>();
    auto labs=open(owner,*machine,Kind::labs,false);
    auto switchPanel=[&](int section) {
        SendMessageW(GetDlgItem(labs,selector),CB_SETCURSEL,section,0);
        SendMessageW(labs,WM_COMMAND,MAKEWPARAM(selector,CBN_SELCHANGE),0);
    };
    auto button=[&](int id){ SendMessageW(labs,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),0); };
    auto contains=[&](const std::wstring& word){
        wchar_t result[4096]{};
        GetWindowTextW(GetDlgItem(labs,text),result,4096);
        return std::wstring(result).find(word)!=std::wstring::npos;
    };
    bool pass=contains(L"$0A000");
    switchPanel(ioPanel); pass=pass&&contains(L"$A7DA");
    switchPanel(matrixPanel); button(keyId+7); pass=pass&&contains(L"Colonna 7");
    switchPanel(busPanel); button(action+1); pass=pass&&contains(L"Indice palette 11");
    switchPanel(cpuPanel); button(action+1); pass=pass&&contains(L"$0F");
    auto keys=open(owner,*machine,Kind::keys,false);
    auto key=GetDlgItem(keys,keyId+3*8+5);
    pass=pass&&key;
    if(key) {
        SendMessageW(key,WM_LBUTTONDOWN,MK_LBUTTON,0);
        pass=pass&&(machine->bus.keys[3]&32);
        SendMessageW(key,WM_LBUTTONUP,0,0);
    }
    const auto joy=GetDlgItem(keys,joyId+2);
    pass=pass&&joy;
    if(joy) {
        SendMessageW(joy,WM_LBUTTONDOWN,MK_LBUTTON,0);
        int directions=255, buttons=255;
        mergeVirtualJoystick(owner,directions,buttons);
        pass=pass&&directions==251&&buttons==255;
        SendMessageW(joy,WM_LBUTTONUP,0,0);
    }
    closeTools(owner);
    int directions=255, buttons=255;
    mergeVirtualJoystick(owner,directions,buttons);
    return pass&&!IsWindow(labs)&&!IsWindow(keys)&&!(machine->bus.keys[3]&32)&&directions==255&&buttons==255;
}
}

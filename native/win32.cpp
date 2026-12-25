#include "resources.h"
#include "machine.hpp"
#include "embedded_open_rom.hpp"
#include "recent_sessions.hpp"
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
constexpr wchar_t title[]=L"Flo-EMU 0.4.4 | Florenzi Emulator";
enum Command { Demo=100, Rom, Basic128, Basic10, LoadBin, MountTape, RunTape, Play,
    Stop, Rewind, Cart, Flash, BigCpu, OpenDisk, ExportDisk, Eject, Pause,
    Fullscreen, Debug, Quit, ToggleAudio, SaveState, SaveEncrypted, LoadState, QuickSave, QuickLoad,
    RomPair, Restart, StepFrame, RecordTape, ExportTape, ExportWav, AutoTape, NewDisk, Directory,
    Demo0,Demo33,Demo36,Demo37,Demo38,Demo42,Demo123,Diagnostic,ExportDiag,ExampleTape,
    ToggleCrt, ToggleBorder, Screenshot, OutputSettings, Pad1Settings, Pad2Settings, KeyboardJoy,
    RememberRom, ForgetRom, NewWindow, External,
    RecentStateSave, RecentStateLoad, Back5, Back50, Paste, Keypad, Labs,
    RecordGif, RecordWebm, StopVideo, ToggleFastTape, ToggleHardwarePalette, RomExperimental, OpenMonitor, OpenParams, OpenEmbedded, LoadBookmark, RecentSessions, PsgOff, PsgFE, PsgFF };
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
std::uint64_t recentNow() {
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    return (std::uint64_t(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
}
std::wstring recentDate(std::uint64_t stamp) {
    FILETIME utc{static_cast<DWORD>(stamp),static_cast<DWORD>(stamp>>32)},local{};
    SYSTEMTIME time{};
    if(!FileTimeToLocalFileTime(&utc,&local)||!FileTimeToSystemTime(&local,&time)) return L"Data non disponibile";
    wchar_t result[64]{};
    swprintf(result,64,L"%02u/%02u/%04u  %02u:%02u",unsigned(time.wDay),unsigned(time.wMonth),
             unsigned(time.wYear),unsigned(time.wHour),unsigned(time.wMinute));
    return result;
}
std::wstring recentFirmwareTitle(const flo::RecentSession& e) {
    using Kind=flo::RecentKind;
    if(e.kind==Kind::demo) return e.demoMode==123?L"Demo Tramonto":L"Demo video - modo "+std::to_wstring(e.demoMode);
    if(e.kind==Kind::diagnostic) return L"PC128 - ROM diagnostica";
    if(e.kind==Kind::embedded) return L"Olivetti Prodest PC128 - OPEN integrata";
    const std::wstring model=e.model==flo::Model::mo6?L"Thomson MO6":e.model==flo::Model::mo5nr?L"Thomson MO5NR":L"Olivetti Prodest PC128";
    return model+(e.experimental?L" - ROM sperimentale":e.open?L" - OPEN esterna":L" - ROM esterna");
}
std::wstring recentTitle(const flo::RecentSession& e) {
    return flo::isTapeRecent(e)?e.tape.path.filename().wstring():recentFirmwareTitle(e);
}
std::wstring recentSource(const flo::RecentSession& e) {
    if(flo::isTapeRecent(e)) {
        const wchar_t* mode=e.tape.mode==flo::RecentTapeMode::direct?L"Rapido":e.tape.mode==flo::RecentTapeMode::sequential?L"Sequenziale":L"Inserita";
        return recentFirmwareTitle(e)+L" | "+mode;
    }
    using Kind=flo::RecentKind;
    if(e.kind==Kind::demo) return L"Demo locale";
    if(e.kind==Kind::embedded) return L"Firmware incluso nell'emulatore";
    if(e.kind==Kind::diagnostic) return L"Diagnostica inclusa nell'emulatore";
    std::wstring result;
    for(const auto& path:e.paths) {
        if(!result.empty()) result+=L" + ";
        result+=path.filename().wstring();
    }
    return result;
}
constexpr int recentListId=1300,recentRemoveId=1301,recentClearId=1302,recentTapesId=1303,recentFirmwareId=1304;
struct RecentForm {
    const std::vector<flo::RecentSession>& entries;
    bool smoke{};
    int selected{-1}, operation{};
    bool drawOk{};
    bool tapeView{};
    unsigned tapeCount{},firmwareCount{};
};
bool drawRecentRow(HDC dc,RECT rect,const flo::RecentSession& e,bool selected,bool focused) {
    const auto bg=selected?COLOR_HIGHLIGHT:COLOR_WINDOW, fg=selected?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT;
    FillRect(dc,&rect,GetSysColorBrush(bg));
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,GetSysColor(fg));
    const int height=rect.bottom-rect.top, thumbH=std::max(1,height-12);
    const int thumbW=thumbH*flo::recentWidth/flo::recentHeight;
    RECT preview{rect.right-thumbW-10,rect.top+6,rect.right-10,rect.bottom-6};
    RECT line{rect.left+10,rect.top+10,std::max(rect.left+10,preview.left-10),rect.top+32};
    const auto titleText=recentTitle(e), dateText=recentDate(e.opened), sourceText=recentSource(e);
    const auto baseFont=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    const auto previous=SelectObject(dc,baseFont);
    LOGFONTW log{};
    HFONT bold{};
    if(GetObjectW(baseFont,sizeof log,&log)) {log.lfWeight=FW_BOLD;bold=CreateFontIndirectW(&log);}
    if(bold) SelectObject(dc,bold);
    DrawTextW(dc,titleText.c_str(),-1,&line,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    SelectObject(dc,baseFont);
    line.top+=20;line.bottom+=20;
    DrawTextW(dc,dateText.c_str(),-1,&line,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    line.top+=17;line.bottom+=17;
    DrawTextW(dc,sourceText.c_str(),-1,&line,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    if(previous)SelectObject(dc,previous);
    if(bold)DeleteObject(bold);
    BITMAPINFO bitmap{};
    bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth=flo::recentWidth;
    bitmap.bmiHeader.biHeight=-static_cast<LONG>(flo::recentHeight);
    bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;
    const auto black=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    FrameRect(dc,&preview,black);
    SetStretchBltMode(dc,COLORONCOLOR);
    const auto lines=StretchDIBits(dc,preview.left+1,preview.top+1,thumbW-2,thumbH-2,
        0,0,flo::recentWidth,flo::recentHeight,e.thumbnail.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
    if(focused)DrawFocusRect(dc,&rect);
    return lines!=0 && lines!=static_cast<int>(GDI_ERROR);
}
INT_PTR CALLBACK recentProcedure(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
    auto* form=reinterpret_cast<RecentForm*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if(msg==WM_MEASUREITEM) {
        auto* measure=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
        if(measure && measure->CtlID==recentListId) {
            HDC dc=GetDC(dialog);
            const int dpi=dc?GetDeviceCaps(dc,LOGPIXELSY):96;
            if(dc)ReleaseDC(dialog,dc);
            measure->itemHeight=MulDiv(90,dpi,96);
            return TRUE;
        }
    }
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<RecentForm*>(lp);
        SetWindowLongPtrW(dialog,DWLP_USER,lp);
        SetWindowTextW(dialog,L"Sessioni recenti - Flo-EMU");
        const auto font=GetStockObject(DEFAULT_GUI_FONT);
        auto add=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id) {
            RECT r{x,y,x+w,y+h};MapDialogRect(dialog,&r);
            const auto c=CreateWindowExW(id==recentListId?WS_EX_CLIENTEDGE:0,cls,text,style|WS_CHILD|WS_VISIBLE,
                r.left,r.top,r.right-r.left,r.bottom-r.top,dialog,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                GetModuleHandleW(nullptr),nullptr);
            if(c)SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
            return c;
        };
        const auto tapeLabel=L"Cassette ("+std::to_wstring(form->tapeCount)+L")";
        const auto firmwareLabel=L"Firmware ("+std::to_wstring(form->firmwareCount)+L")";
        add(L"BUTTON",tapeLabel.c_str(),WS_TABSTOP,10,7,90,17,recentTapesId);
        add(L"BUTTON",firmwareLabel.c_str(),WS_TABSTOP,106,7,90,17,recentFirmwareId);
        EnableWindow(GetDlgItem(dialog,form->tapeView?recentTapesId:recentFirmwareId),FALSE);
        add(L"STATIC",L"Anteprima dell'area video emulata",0,205,10,165,12,0);
        add(L"STATIC",form->tapeView?L"Riapri ricarica la cassetta dall'inizio con il firmware associato.":L"Riapri riavvia soltanto il firmware, non ripristina RAM o stati.",0,10,29,355,12,0);
        const auto list=add(L"LISTBOX",L"",WS_TABSTOP|WS_VSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT,10,45,360,200,recentListId);
        for(const auto& e:form->entries) SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(recentTitle(e).c_str()));
        if(!form->entries.empty()) SendMessageW(list,LB_SETCURSEL,0,0);
        else add(L"STATIC",form->tapeView?L"Nessuna cassetta recente.":L"Nessun firmware recente.",0,18,55,335,15,0);
        add(L"BUTTON",L"Riapri",BS_DEFPUSHBUTTON|WS_TABSTOP,10,253,78,17,IDOK);
        add(L"BUTTON",L"Rimuovi",WS_TABSTOP,94,253,78,17,recentRemoveId);
        add(L"BUTTON",L"Svuota tutto",WS_TABSTOP,178,253,90,17,recentClearId);
        add(L"BUTTON",L"Chiudi",WS_TABSTOP,292,253,78,17,IDCANCEL);
        for(int id:{IDOK,recentRemoveId}) EnableWindow(GetDlgItem(dialog,id),!form->entries.empty());
        EnableWindow(GetDlgItem(dialog,recentClearId),form->tapeCount+form->firmwareCount>0||!form->entries.empty());
        if(form->smoke) {
            // Validate actual dialog controls and paint the thumbnail into a
            // private memory bitmap without displaying or capturing the desktop.
            HDC screen=GetDC(dialog), mem=screen?CreateCompatibleDC(screen):nullptr;
            HBITMAP image=screen?CreateCompatibleBitmap(screen,600,90):nullptr;
            if(mem&&image&&!form->entries.empty() && SendMessageW(list,LB_GETCOUNT,0,0)==static_cast<LRESULT>(form->entries.size())) {
                const auto old=SelectObject(mem,image);
                form->drawOk=drawRecentRow(mem,{0,0,600,90},form->entries[0],false,false);
                const auto first=GetPixel(mem,470,10);
                bool varied=false;
                for(int y=10;y<78;y+=8)for(int x=470;x<585;x+=8)
                    if(GetPixel(mem,x,y)!=first) varied=true;
                form->drawOk=form->drawOk && varied;
                SelectObject(mem,old);
            }
            if(image)DeleteObject(image);
            if(mem)DeleteDC(mem);
            if(screen)ReleaseDC(dialog,screen);
            if(form->drawOk) SendMessageW(dialog,WM_COMMAND,IDOK,0);
            else EndDialog(dialog,IDCANCEL);
        }
        return TRUE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM) {
        const auto* draw=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if(draw && draw->CtlID==recentListId && draw->itemID<form->entries.size()) {
            drawRecentRow(draw->hDC,draw->rcItem,form->entries[draw->itemID],
                          (draw->itemState&ODS_SELECTED)!=0,(draw->itemState&ODS_FOCUS)!=0);
            return TRUE;
        }
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)) {EndDialog(dialog,IDCANCEL);return TRUE;}
    if(msg==WM_COMMAND) {
        const int command=LOWORD(wp);
        if(command==IDOK || command==recentRemoveId || (command==recentListId && HIWORD(wp)==LBN_DBLCLK)) {
            const auto index=SendDlgItemMessageW(dialog,recentListId,LB_GETCURSEL,0,0);
            if(index==LB_ERR || std::size_t(index)>=form->entries.size())return TRUE;
            form->selected=static_cast<int>(index);
            form->operation=command==recentRemoveId?2:1;
            EndDialog(dialog,IDOK);return TRUE;
        }
        if(command==recentTapesId || command==recentFirmwareId) {
            form->operation=command==recentTapesId?4:5;EndDialog(dialog,IDOK);return TRUE;
        }
        if(command==recentClearId) {
            if(MessageBoxW(dialog,L"Svuotare entrambe le liste recenti? ROM, cassette e salvataggi non saranno eliminati.",L"Flo-EMU",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES) {
                form->operation=3;EndDialog(dialog,IDOK);
            }
            return TRUE;
        }
    }
    return FALSE;
}
bool showRecentDialog(HWND parent,RecentForm& form) {
    struct alignas(DWORD){DLGTEMPLATE header;WORD menu,cls,title;} layout{};
    layout.header.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
    layout.header.cx=380;layout.header.cy=280;
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.header,parent,
                                              recentProcedure,reinterpret_cast<LPARAM>(&form));
    if(result==-1) throw std::runtime_error("Impossibile aprire le sessioni recenti.");
    return result==IDOK;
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
    flo::PaletteProfile paletteProfile=flo::PaletteProfile::ef9369;
    std::vector<std::filesystem::path> romPaths;
    std::filesystem::path recentPath;
    std::vector<flo::RecentSession> recents;
    bool recentActive{}, recentPending{}, recentFailed{};
    std::uint64_t recentOpened{},recentTapeOpened{};
    std::optional<flo::RecentTape> mountedRecentTape;
    bool recentTapeContext{},recentTapeActive{};
    unsigned paintCount{}, bufferedCount{};
    PaintBuffer paintBuffer;
    int keyboardDirections{255}, keyboardButtons{255};
    int soundVolume{45}, tapeVolume{10};
    bool crtOn{}, borderOn{true}, joystickKeys{}, automaticGameKeys{}, fastTapeOn{true}, warpMuted{};
    std::wstring lastTitle;
    bool experimentalRom{};
    int lastRomMode{-1};
    flo::Bytes quickState;
    std::vector<std::uint32_t> pixels=std::vector<std::uint32_t>(640*200), bordered;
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
    bool isOpenRom() const { return flo::isOpenPc128Rom(machine.bus.firmware); }
    void updateRomMenu() {
        const bool open=isOpenRom();
        const bool v1=flo::hasOpenPc128V1Menu(machine.bus.firmware);
        const int mode=experimentalRom?2:v1?3:open?1:0;
        if(!menu || lastRomMode==mode) return;
        lastRomMode=mode;
        ModifyMenuW(menu,Basic10,MF_BYCOMMAND|MF_STRING,Basic10,open&&!v1?L"Monitor (ROM Open)":L"BASIC 1.0");
        for(int id:{OpenMonitor,OpenParams}) EnableMenuItem(menu,id,MF_BYCOMMAND|(v1?MF_ENABLED:MF_GRAYED));
        ModifyMenuW(menu,RunTape,MF_BYCOMMAND|MF_STRING,RunTape,open?L"Avvia K7 (ROM Open, sperimentale)...":L"Avvia BIN da cassetta...");
        ModifyMenuW(menu,AutoTape,MF_BYCOMMAND|MF_STRING,AutoTape,open?L"K7 da nastro inserito (ROM Open)":L"Avvia nastro in BASIC 1.0");
        for(int id:{Basic128,Basic10,AutoTape,RunTape,RememberRom})
            EnableMenuItem(menu,id,MF_BYCOMMAND|(experimentalRom?MF_GRAYED:MF_ENABLED));
        DrawMenuBar(window);
    }
    bool canWarpTape() const {
        const auto& b=machine.bus;
        return fastTapeOn && !paused && !dialog && b.tapeReading() &&
               !b.tapeRecorder && !recorder.active();
    }
    std::wstring tapeTitle() const {
        const auto& b=machine.bus;
        std::wstring result=title;
        if(isOpenRom()) result+=L" | ROM Open";
        else if(experimentalRom) result+=L" | ROM PC128 sperimentale (avvio manuale)";
        if(b.tapeRecorder) return result+L" | Registrazione cassetta (1x)";
        if(b.wave.empty()) return result;
        const auto progress=std::min<std::uint64_t>(100,b.tapePulse()*100/b.wave.size());
        result+=L" | Nastro "+std::to_wstring(progress)+L"% - ";
        if(autoplayFrame) return result+L"Avvio BASIC in corso";
        if(b.playing && !b.tapeMotorOn()) return result+L"Motore fermo (PLAY armato)";
        if(b.tapeReading()) {
            if(canWarpTape()) return result+(speaker.active()?L"Lettura accelerata (audio sospeso)":L"Lettura accelerata");
            return result+L"Lettura (1x)";
        }
        if(b.tapePulse()>=b.wave.size()) return result+L"Fine nastro";
        return result+L"Fermo";
    }
    void renderCurrent() { machine.render(pixels.data(),paletteProfile); }
    void frame() {
        updateRomMenu();
        if(menu)for(auto id:{PsgOff,PsgFE,PsgFF})CheckMenuItem(menu,id,MF_BYCOMMAND|((id==PsgFE?0xfe:id==PsgFF?0xff:0)==machine.bus.psg.address?MF_CHECKED:MF_UNCHECKED));
        const auto currentTitle=tapeTitle();
        if(currentTitle!=lastTitle) {
            SetWindowTextW(window,currentTitle.c_str());
            lastTitle=currentTitle;
        }
        renderCurrent();
        if(recentPending && machine.bus.frames>=220) captureRecent();
        InvalidateRect(window,nullptr,FALSE);
        UpdateWindow(window);
    }
    int displayWidth() const { return borderOn?flo::borderedWidth:flo::screenWidth; }
    int displayRows() const { return borderOn?flo::borderedRows:flo::screenRows; }
    const std::vector<std::uint32_t>& displayPixels() {
        if (!borderOn) return pixels;
        flo::composeBorder(pixels,machine.bus,bordered,paletteProfile);
        return bordered;
    }
    void paint() {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(window,&ps);
        RECT r{};
        GetClientRect(window,&r);
        const int sw=r.right, sh=r.bottom;
        if (sw>0 && sh>0) {
            const int width=displayWidth(), rows=displayRows();
            const auto fit=flo::fitScreen(sw,sh,width,rows);
            const int w=fit.width,h=fit.height;
            const int x=(sw-w)/2, y=(sh-h)/2;
            const auto& raw=displayPixels();
            const auto& shown=crtOn?crt.draw(raw,crtOptions,width,rows):raw;
            const int height=crtOn?rows*2:rows;
            bitmap.bmiHeader.biWidth=width;
            bitmap.bmiHeader.biHeight=-height;
            const auto black=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            const auto draw=[&](HDC out) {
                SetStretchBltMode(out,COLORONCOLOR);
                const int lines=StretchDIBits(out,x,y,w,h,0,0,width,height,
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
    void setWarpMute(bool mute) {
        if(warpMuted!=mute) {
            speaker.flush();
            machine.bus.audio.pcm.clear();
            warpMuted=mute;
        }
    }
    // Real CPU frames with their original cycles. During fast loading only the
    // host wait/painting is reduced. Return periodically to the window pump.
    unsigned runTick() {
        const auto deadline=Clock::now()+std::chrono::milliseconds(12);
        unsigned count=0;
        do {
            setWarpMute(canWarpTape());
            runFrame(warpMuted);
            ++count;
        } while(count<128 && canWarpTape() && Clock::now()<deadline);
        if(!canWarpTape()) setWarpMute(false);
        return count;
    }
    void runFrame(bool muteOutput=false) {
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
                paste.enqueue(m.bus.model,m.tapeBootCommand());
            }
        }
        const auto hostKeys=m.bus.keys;
        paste.advance(m.bus);
        try { m.runFrame(); }
        catch (...) { m.bus.keys=hostKeys; throw; }
        m.bus.keys=hostKeys;
        if(!m.bus.tapeRecorder) history.capture(m);
        if(recorder.active()) {
            renderCurrent();
            if(recorder.submit(pixels,audio.pcm)) recorder.stop();
        }
        if (speaker.active() && !muteOutput) {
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
    void loadRecents() {
        if(recentPath.empty()) return;
        try {
            recents=std::filesystem::exists(recentPath)?flo::decodeRecents(flo::readFile(recentPath,flo::recentFileLimit)):
                std::vector<flo::RecentSession>{};
            recentFailed=false;
        } catch(...) {
            recents.clear();
            recentFailed=true;
        }
    }
    void configureRecents(const std::filesystem::path& path) {
        recentPath=path;
        loadRecents();
    }
    void persistRecents() {
        if(recentPath.empty()||recentFailed) return;
        try {
            std::filesystem::create_directories(recentPath.parent_path());
            writeStateFile(recentPath,flo::encodeRecents(recents));
        } catch(...) {recentFailed=true;}
    }
    void beginRecent(bool retainTape=false) {
        if(!retainTape)mountedRecentTape.reset();
        recentTapeContext=recentTapeActive=false;
        if(recentPath.empty())return;
        recentActive=recentPending=true;recentOpened=recentNow();
    }
    void beginTapeRecent(flo::RecentTapeMode mode) {
        if(!mountedRecentTape)return;
        mountedRecentTape->mode=mode;
        recentTapeContext=true;
        recentTapeOpened=recentNow();
        recentTapeActive=recentPending=!recentPath.empty();
    }
    void forgetTapeTracking() {
        mountedRecentTape.reset();recentTapeContext=recentTapeActive=false;
        recentActive=recentPending=false;
    }
    flo::RecentSession currentRecent(bool withTape=false) {
        using Kind=flo::RecentKind;
        const auto& b=machine.bus;
        flo::RecentSession e;
        e.opened=recentOpened;e.model=b.model;e.demoMode=b.demoMode;
        if(b.firmware.empty())e.kind=Kind::demo;
        else {
            e.hash=digest(b.firmware);
            e.open=isOpenRom();e.experimental=experimentalRom;
            if(!romPaths.empty()) {
                e.kind=Kind::external;
                for(const auto& path:romPaths)e.paths.push_back(std::filesystem::absolute(path));
            } else if(e.hash==flo::embeddedOpenRomSha256)e.kind=Kind::embedded;
            else e.kind=Kind::diagnostic;
        }
        if(withTape && mountedRecentTape) {
            e.tape=*mountedRecentTape;
            e.opened=recentTapeOpened;
        }
        e.thumbnail=flo::recentThumbnail(machine,paletteProfile);
        return e;
    }
    void captureRecent() {
        recentPending=false;
        if((recentTapeContext?!recentTapeActive:!recentActive)||recentPath.empty())return;
        try {
            // Merge with another window's bounded history before writing.
            loadRecents();
            if(recentFailed)return;
            flo::upsertRecent(recents,currentRecent(recentTapeContext));
            persistRecents();
        } catch(...) {recentFailed=true;}
    }
    void openRecent(flo::RecentSession e) {
        using Kind=flo::RecentKind;
        // The entire cassette is verified before resetting any active firmware.
        // Pass the same, already verified bytes to the normal openTape entry point
        // after reopening the associated firmware; avoid a second file read.
        flo::Bytes verifiedTape;
        if(flo::isTapeRecent(e)) {
            if(e.experimental)throw std::runtime_error("ROM sperimentale: apri il firmware e la cassetta manualmente.");
            if(!std::filesystem::is_regular_file(e.tape.path))
                throw std::runtime_error("Cassetta recente non trovata. Il file potrebbe essere stato spostato o eliminato.");
            verifiedTape=flo::readFile(e.tape.path,flo::wavCassetteLimit);
            if(digest(verifiedTape)!=e.tape.hash)
                throw std::runtime_error("La cassetta recente e stata modificata. Apri nuovamente il file dal menu Cassetta.");
        }
        cleanDisk();
        if(e.kind==Kind::embedded) {
            if(e.hash!=flo::embeddedOpenRomSha256)throw std::runtime_error("La versione della ROM OPEN integrata e cambiata. Apri quella attuale dal menu Avvio.");
            bootEmbedded();
        } else if(e.kind==Kind::external) {
            // Validate the actual file(s) against the original combined SHA
            // and model before resetting or changing the running emulator.
            openRom(e.paths,e.experimental,e.hash,e.model);
        } else if(e.kind==Kind::diagnostic) {
            auto data=flo::diagnosticRom();
            if(digest(data)!=e.hash)throw std::runtime_error("La ROM diagnostica e cambiata.");
            captureRecent();machine.reset(std::move(data));romPaths.clear();experimentalRom=false;
            paused=false;beginRecent();
        } else {
            captureRecent();flo::selectDemoMode(machine,e.demoMode);romPaths.clear();experimentalRom=false;
            paused=false;beginRecent();
        }
        history.clear();paste.clear();autoplayFrame=0;
        if(flo::isTapeRecent(e)) {
            // A game reopen is one game session, not a new firmware preview of
            // the blank reset screen. Preserve the prior firmware chronology.
            recentActive=recentPending=false;
            openTape(e.tape.path,true,&verifiedTape,e.tape.hash);
        }
    }
    void removeRecent(const flo::RecentSession& item) {
        if(flo::isTapeRecent(item)) {
            if(recentTapeActive && mountedRecentTape && flo::sameRecent(currentRecent(true),item))
                recentTapeActive=recentPending=false;
        } else if(recentActive && flo::sameRecent(currentRecent(),item)) {
            recentActive=false;if(!recentTapeContext)recentPending=false;
        }
        recents.erase(std::remove_if(recents.begin(),recents.end(),[&](const auto& e){
            return flo::sameRecent(e,item);
        }),recents.end());
        persistRecents();
    }
    void clearRecents() {
        recentActive=recentPending=recentTapeActive=false;
        recents.clear();persistRecents();
    }
    void recentPanel() {
        if(recentActive||recentTapeActive)captureRecent();else loadRecents();
        if(recentFailed)MessageBoxW(window,L"La cronologia locale non e disponibile. Le sessioni non verranno sovrascritte.",L"Flo-EMU",MB_OK|MB_ICONWARNING);
        bool tapes=std::any_of(recents.begin(),recents.end(),flo::isTapeRecent);
        for(;;) {
            std::vector<flo::RecentSession> visible;
            for(const auto& item:recents)if(flo::isTapeRecent(item)==tapes)visible.push_back(item);
            RecentForm form{visible};
            form.tapeView=tapes;
            form.tapeCount=static_cast<unsigned>(std::count_if(recents.begin(),recents.end(),flo::isTapeRecent));
            form.firmwareCount=static_cast<unsigned>(recents.size())-form.tapeCount;
            if(!showRecentDialog(window,form))return;
            if(form.operation==1 && form.selected>=0) {
                openRecent(visible.at(std::size_t(form.selected)));
                return;
            }
            if(form.operation==2 && form.selected>=0)removeRecent(visible.at(std::size_t(form.selected)));
            else if(form.operation==3)clearRecents();
            else if(form.operation==4||form.operation==5)tapes=form.operation==4;
            else return;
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
        const bool joyOnly=joystickKeys&&!automaticGameKeys&&(vk==VK_UP||vk==VK_DOWN||vk==VK_LEFT||vk==VK_RIGHT||vk==VK_SPACE);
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
    void setJoystickKeys(bool enabled,bool automatic=false) {
        if(joystickKeys!=enabled||automaticGameKeys!=automatic) {
            machine.bus.keys.fill(0);
            keyboardDirections=keyboardButtons=255;
            machine.bus.directions=machine.bus.buttons=255;
        }
        joystickKeys=enabled;automaticGameKeys=automatic&&enabled;
        if(menu)CheckMenuItem(menu,KeyboardJoy,MF_BYCOMMAND|(enabled?MF_CHECKED:MF_UNCHECKED));
    }
    void basic(int button,bool armTape=false) {
        if(!armTape)setJoystickKeys(false);
        auto& m=machine;
        if (m.bus.firmware.empty()) throw std::runtime_error("Apri prima una ROM.");
        if(experimentalRom) throw std::runtime_error("ROM sperimentale: usa il menu del firmware manualmente.");
        cleanDisk();
        auto disk=std::move(m.bus.disk);
        auto cart=std::move(m.bus.cartridge);
        auto wave=std::move(m.bus.wave);
        auto tape=std::move(m.bus.tapeData);
        m.reset(m.bus.firmware,m.bus.model);
        m.bus.disk=std::move(disk); m.bus.cartridge=std::move(cart); m.bus.wave=std::move(wave);
        m.bus.tapeData=std::move(tape);
        if(armTape && !m.bus.wave.empty()) m.bus.playing=true;
        const bool v1=flo::hasOpenPc128V1Menu(m.bus.firmware);
        if(button>=4&&!v1) throw std::runtime_error("Opzione prevista dal nuovo menu OPEN.");
        const wchar_t choice=button==1?L'1':button==2?L'2':button==3?(v1?L'K':L'3'):button==4?L'M':L'3';
        if(v1){
            // New menu is intentionally given 200 frames before the key.
            flo::KeyPaste selection; selection.enqueue(m.bus.model,std::wstring(1,choice));
            for(int i=0;i<220;++i){auto keys=m.bus.keys;if(i>=200)selection.advance(m.bus);m.runFrame();m.bus.keys=keys;}
        }else{
            const int mask=button==1?32:button==2?16:8;
            for(int i=0;i<100;++i){m.bus.keys[7]=(i>=83&&i<89)?mask:0;m.runFrame();}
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
        if(flo::isOpenPc128Rom(data)) return flo::Model::pc128;
        const auto sha=digest(data);
        if (sha=="0971e6e33c2ec6547424323bfcf9467182edd751caa4f8818d387cc80b3bdb2d") return flo::Model::mo5nr;
        if (sha=="0260b41a21339eec156a941f6b24826891060c8b6402fcb66a4004d49138d8db" ||
            sha=="9d387585f1df53207bafb7926053d3e541b8b8cc38aacab8fece92bc99ac95dd" ||
            sha=="357135a8804f97148fcf30e6ea96c800005570bb0c6906b40d15ca9e30e4fc9b") return flo::Model::mo6;
        if (sha=="73bd613fe171d6486a1a0ae50d526a643c0201a904081d215cd4646876a0e038" || data==flo::diagnosticRom())
            return flo::Model::pc128;
        return {};
    }
    void openRom(std::vector<std::filesystem::path> paths,bool allowUnknown=false,
                 const std::string& expectedHash={},std::optional<flo::Model> expectedModel={}) {
        if (paths.empty() || paths.size()>2) throw std::runtime_error("Configura una ROM oppure due chip.");
        if(!expectedHash.empty())for(const auto& path:paths)if(!std::filesystem::is_regular_file(path))
            throw std::runtime_error("ROM recente non trovata. Il file potrebbe essere stato spostato o eliminato.");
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
        const bool unknown=!model;
        if(!model && allowUnknown && paths.size()==1 && flo::hasPc128ResetVectors(data)) model=flo::Model::pc128;
        if(!model) throw std::runtime_error(allowUnknown?"ROM sperimentale: servono 64 KiB e vettori di reset PC128 validi.":"ROM PC128, MO6, MO5NR o PC128 Open non riconosciuta. Per una ROM compatibile di 64 KiB usa l'avvio sperimentale.");
        if(!expectedHash.empty() && (digest(data)!=expectedHash || (expectedModel && *expectedModel!=*model)))
            throw std::runtime_error("La ROM recente e stata modificata. Riaprila dal menu Avvio per verificare la nuova versione.");
        cleanDisk(); captureRecent(); machine.reset(std::move(data),*model);
        experimentalRom=unknown;
        romPaths=std::move(paths); autoplayFrame=0; paused=false; beginRecent();
    }
    void bootEmbedded() {
        flo::Bytes data(std::begin(flo::embeddedOpenRom),std::end(flo::embeddedOpenRom));
        if(!flo::hasOpenPc128V1Menu(data) || digest(data)!=flo::embeddedOpenRomSha256)
            throw std::runtime_error("ROM OPEN integrata: verifica di integrita fallita.");
        cleanDisk(); captureRecent(); machine.reset(std::move(data),flo::Model::pc128);
        experimentalRom=false; romPaths.clear(); autoplayFrame=0; paused=false; beginRecent();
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
    void restart(bool capture=true) {
        cleanDisk(); if(capture)captureRecent();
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
        autoplayFrame=0; beginRecent(true);
    }
    void startMountedTape() {
        if(experimentalRom) throw std::runtime_error("ROM sperimentale: inserisci la cassetta e usa il firmware manualmente.");
        if(isOpenRom()) {
            // Old OPEN menu uses 3; v1 uses K. Both route through the guest loader.
            // Never type a Microsoft BASIC LOADM command into its monitor.
            autoplayFrame=0;
            basic(3,true);
        } else {
            basic(2);
            machine.bus.position=0;
            autoplayFrame=machine.bus.frames+50;
        }
        setJoystickKeys(machine.tapeBootCommand().rfind(L"LOADM",0)==0,true);
        paused=false;
        beginTapeRecent(flo::RecentTapeMode::sequential);
    }
    bool openTape(const std::filesystem::path& path,bool run,const flo::Bytes* verified=nullptr,const std::string& expectedHash={}) {
        if(run && experimentalRom) throw std::runtime_error("ROM sperimentale: inserisci la cassetta e usa PLAY manualmente.");
        const auto data=verified?flo::Bytes{}:flo::readFile(path,flo::wavCassetteLimit);
        const auto& bytes=verified?*verified:data;
        const auto hash=digest(bytes);
        if(!expectedHash.empty()&&hash!=expectedHash)throw std::runtime_error("Cassetta recente modificata.");
        const auto fullPath=std::filesystem::absolute(path);
        captureRecent();
        autoplayFrame=0;
        const bool allowDirect=run; // single-stage BIN uses existing validated instant loader; multistage falls back to guest
        const bool direct=machine.loadTape(bytes,allowDirect,allowDirect);
        mountedRecentTape=flo::RecentTape{direct?flo::RecentTapeMode::direct:flo::RecentTapeMode::mounted,fullPath,hash};
        beginTapeRecent(mountedRecentTape->mode);
        if(run && !direct) startMountedTape();
        if(run && direct) {setJoystickKeys(true,true); paused=false;}
        return direct;
    }
    void action(int id) {
        auto& m=machine;
        switch(id) {
        case Demo: case Demo123: case Demo0: case Demo33: case Demo36: case Demo37: case Demo38: case Demo42:
        case Rom: case RomPair: case RomExperimental: case OpenEmbedded: case LoadBookmark: case Restart: case Basic128: case Basic10: case OpenMonitor: case OpenParams: case LoadBin:
        case RunTape: case MountTape: case RecordTape: case AutoTape: case Cart: case BigCpu: case Flash:
        case OpenDisk: case Eject: case LoadState: case QuickLoad: case RecentStateLoad: case Debug: case Diagnostic:
            history.clear(); paste.clear(); autoplayFrame=0; break;
        default: break;
        }
        switch(id) {
        case Quit: SendMessageW(window,WM_CLOSE,0,0); return;
        case Demo: case Demo123: case Demo0: case Demo33: case Demo36: case Demo37: case Demo38: case Demo42: {
            cleanDisk(); captureRecent(); romPaths.clear(); autoplayFrame=0; experimentalRom=false;
            int mode=id==Demo0?0:id==Demo33?33:id==Demo36?36:id==Demo37?37:id==Demo38?38:id==Demo42?42:123;
            flo::selectDemoMode(m,mode); paused=false; beginRecent(); break;
        }
        case Rom: case RomPair: case RomExperimental: {
            const auto p1=choose(L"Firmware MO (*.rom;*.bin)\0*.rom;*.bin\0Tutti i file\0*.*\0");
            if(p1.empty()) break;
            if(id==Rom) openRom({p1});
            else if(id==RomExperimental) {
                if(MessageBoxW(window,L"Avviare una ROM PC128 non riconosciuta in modalita sperimentale? I vettori vengono verificati, ma la compatibilita non e garantita. BASIC e K7 richiedono selezione manuale.",L"ROM PC128 sperimentale",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)==IDYES)
                    openRom({p1},true);
            }
            else {
                const auto p2=choose(L"Secondo chip (*.rom;*.bin)\0*.rom;*.bin\0Tutti i file\0*.*\0");
                if(!p2.empty()) openRom({p1,p2});
            }
            break;
        }
        case OpenEmbedded: bootEmbedded(); break;
        case LoadBookmark: restoreRomBookmark(); break;
        case Restart: restart(); break;
        case StepFrame: paused=true; runFrame(); break;
        case RememberRom: {
            if(romPaths.empty()) throw std::runtime_error("Apri prima una ROM da salvare.");
            if(experimentalRom) throw std::runtime_error("La ROM sperimentale non puo essere avviata automaticamente.");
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
        case Diagnostic: cleanDisk(); captureRecent(); m.reset(flo::diagnosticRom()); romPaths.clear(); autoplayFrame=0; experimentalRom=false; paused=false; beginRecent(); break;
        case ExportDiag: case ExampleTape: case NewDisk: {
            const auto path=id==ExportDiag?choose(L"ROM (*.rom)\0*.rom\0",L"rom"):
                id==ExampleTape?choose(L"Cassetta MO (*.k7)\0*.k7\0",L"k7"):
                choose(L"Floppy (*.fd)\0*.fd\0",L"fd");
            if(!path.empty()) writeStateFile(path,id==ExportDiag?flo::diagnosticRom():
                                             id==ExampleTape?flo::sampleTape():flo::blankDisk());
            break;
        }
        case Basic128: captureRecent(); basic(1); beginRecent(true); break;
        case Basic10: captureRecent(); basic(2); beginRecent(true); break;
        case OpenMonitor: captureRecent(); basic(4); beginRecent(true); break;
        case OpenParams: captureRecent(); basic(5); beginRecent(true); break;
        case LoadBin: {
            auto path=choose(L"Programma binario (*.bin)\0*.bin\0");
            if (!path.empty()) {captureRecent();m.loadProgram(flo::readFile(path,0x7000),0x3000);forgetTapeTracking();}
            break;
        }
        case MountTape: case RunTape: {
            auto path=choose(L"Cassetta MO (*.k7;*.k5;*.wav)\0*.k7;*.k5;*.wav\0");
            if (!path.empty()) openTape(path,id==RunTape);
            break;
        }
        case Play:
            if(m.bus.tapeRecorder) throw std::runtime_error("Ferma prima la registrazione.");
            if (m.bus.wave.empty()) throw std::runtime_error("Nessuna cassetta inserita.");
            m.bus.playing=true; if(!recentTapeContext)beginTapeRecent(flo::RecentTapeMode::mounted); break;
        case ToggleFastTape:
            fastTapeOn=!fastTapeOn;
            if(!fastTapeOn) setWarpMute(false);
            CheckMenuItem(menu,ToggleFastTape,MF_BYCOMMAND|(fastTapeOn?MF_CHECKED:MF_UNCHECKED)); break;
        case Stop: autoplayFrame=0; m.stopTape(); setWarpMute(false); break;
        case Rewind: autoplayFrame=0; m.stopTape(); m.bus.position=0; break;
        case RecordTape: captureRecent(); autoplayFrame=0; m.startTapeRecording(); forgetTapeTracking(); paused=false; break;
        case AutoTape:
            if(m.bus.wave.empty()) throw std::runtime_error("Nessuna cassetta inserita.");
            startMountedTape(); break;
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
        case Eject: cleanDisk(); captureRecent(); forgetTapeTracking(); m.bus.disk.reset(); m.bus.cart=0; m.bus.cartridge.reset();
                    m.bus.wave.clear(); m.bus.tapeData.clear(); m.bus.directTape=false;
                    m.bus.playing=false; m.bus.position=0; restart(false); break;
        case ToggleCrt:
            crtOn=!crtOn; CheckMenuItem(menu,ToggleCrt,MF_BYCOMMAND|(crtOn?MF_CHECKED:MF_UNCHECKED)); break;
        case ToggleHardwarePalette:
            paletteProfile=paletteProfile==flo::PaletteProfile::ef9369?flo::PaletteProfile::linear:flo::PaletteProfile::ef9369;
            CheckMenuItem(menu,ToggleHardwarePalette,MF_BYCOMMAND|(paletteProfile==flo::PaletteProfile::ef9369?MF_CHECKED:MF_UNCHECKED)); break;
        case ToggleBorder:
            borderOn=!borderOn;
            CheckMenuItem(menu,ToggleBorder,MF_BYCOMMAND|(borderOn?MF_CHECKED:MF_UNCHECKED)); break;
        case Screenshot: {
            const auto path=choose(L"Immagine PNG (*.png)\0*.png\0",L"png");
            if(!path.empty()) {
                renderCurrent();
                const int width=displayWidth(), rows=displayRows();
                const auto& image=crt.draw(displayPixels(),crtOn?crtOptions:flo::CrtOptions{0,0,0,0},width,rows);
                writeStateFile(path,flo::encodePng(image,width,rows*2));
            }
            break;
        }
        case RecentSessions: recentPanel(); break;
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
            setJoystickKeys(!joystickKeys); break;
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
        case PsgOff: case PsgFE: case PsgFF:
            if(m.bus.tapeRecorder)throw std::runtime_error("Ferma prima la registrazione.");
            m.bus.psg.select(id==PsgFE?0xfe:id==PsgFF?0xff:0);
            history.clear();resetSoundQueue();break;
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
            captureRecent();flo::decodeState(m,data,password.utf8);forgetTapeTracking();
            break;
        }
        case QuickSave: quickState=flo::encodeState(m); break;
        case QuickLoad:
            if (quickState.empty()) throw std::runtime_error("Nessun salvataggio rapido.");
            captureRecent();flo::decodeState(m,quickState);forgetTapeTracking(); break;
        case Pause: paused=!paused; CheckMenuItem(menu,Pause,MF_BYCOMMAND|(paused?MF_CHECKED:MF_UNCHECKED)); break;
        case Fullscreen: fullscreen(); break;
        case RecentStateSave: {
            auto state=flo::encodeState(m);
            writeStateFile(flo::localStatePath(state),state); break;
        }
        case RecentStateLoad: {
            auto identity=flo::encodeState(m);
            captureRecent();flo::decodeState(m,flo::readFile(flo::localStatePath(identity),flo::stateMaxSize));forgetTapeTracking(); break;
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
int smokeRecentSessions() {
    try {
        using Kind=flo::RecentKind;
        const auto testDir=std::filesystem::temp_directory_path()/
            (L"Flo-EMU-recents-smoke-"+std::to_wstring(GetCurrentProcessId()));
        if(std::filesystem::exists(testDir))return 31;
        std::filesystem::create_directories(testDir);
        const auto store=testDir/L"recent-v1.bin";
        App app;app.configureRecents(store);app.bootEmbedded();
        for(unsigned i=0;i<220;++i)app.runFrame(true);
        app.captureRecent();
        if(app.recentFailed||app.recents.size()!=1||app.recents[0].kind!=Kind::embedded ||
           app.recents[0].hash!=flo::embeddedOpenRomSha256||!app.recents[0].paths.empty())return 32;
        const auto original=app.recents[0];
        if(std::all_of(original.thumbnail.begin(),original.thumbnail.end(),[&](auto v){return v==original.thumbnail[0];}))return 33;
        app.renderCurrent();
        for(unsigned y=0;y<flo::recentHeight;++y)for(unsigned x=0;x<flo::recentWidth;++x)
            if(original.thumbnail[y*flo::recentWidth+x]!=app.pixels[y*flo::screenRows/flo::recentHeight*flo::screenWidth+x*flo::screenWidth/flo::recentWidth])return 34;
        App::writeStateFile(testDir/L"recent-thumb.png",flo::encodePng(original.thumbnail,flo::recentWidth,flo::recentHeight));
        // A genuine version-1 fixture has no per-entry media marker.
        auto legacy=flo::encodeRecents({original});
        legacy[3]='1';
        legacy.erase(legacy.end()-flo::recentWidth*flo::recentHeight*3-1);
        App::writeStateFile(store,legacy);
        App second;second.configureRecents(store);
        if(second.recents.size()!=1||second.recents[0].thumbnail!=original.thumbnail||
           flo::isTapeRecent(second.recents[0]))return 35;
        RecentForm form{second.recents,true};
        if(!showRecentDialog(nullptr,form)||!form.drawOk||form.operation!=1||form.selected!=0)return 36;
        second.openRecent(second.recents[0]);
        for(unsigned i=0;i<220;++i)second.runFrame(true);
        if(!second.isOpenRom()||second.machine.bus.peek(0x2040)!='O'||second.machine.bus.peek(0x2043)!='1')return 37;
        auto demo=original;demo.kind=Kind::demo;demo.hash.clear();demo.open=false;demo.demoMode=123;
        second.openRecent(demo);second.captureRecent();
        if(!second.machine.bus.firmware.empty() || second.recents.size()!=2)return 38;
        const auto fixture=testDir/L"fixture.rom";
        auto firmware=flo::diagnosticRom();
        App::writeStateFile(fixture,firmware);
        second.openRom({fixture});second.captureRecent();
        if(second.recents.size()!=3)return 39;
        const auto external=*std::find_if(second.recents.begin(),second.recents.end(),[](auto& e){return e.kind==Kind::external;});
        const auto loadedHash=App::digest(second.machine.bus.firmware);
        second.openRecent(external);
        if(App::digest(second.machine.bus.firmware)!=loadedHash)return 40;
        firmware[0]^=1;App::writeStateFile(fixture,firmware);
        const auto frames=second.machine.bus.frames;
        bool rejected=false;try{second.openRecent(external);}catch(...){rejected=true;}
        if(!rejected||App::digest(second.machine.bus.firmware)!=loadedHash||second.machine.bus.frames!=frames)return 41;
        second.removeRecent(external);second.captureRecent();
        if(second.recents.size()!=2)return 42;
        second.clearRecents();second.captureRecent();
        if(!flo::decodeRecents(flo::readFile(store,flo::recentFileLimit)).empty())return 43;
        // Exact count enforcement, deduplication and malformed/truncated file rejection.
        std::vector<flo::RecentSession> bounded;
        for(unsigned n=0;n<9;++n){auto e=external;e.hash=std::string(63,'a')+char('0'+n);e.opened=n+1;flo::upsertRecent(bounded,std::move(e));}
        if(bounded.size()!=flo::recentLimit||bounded.front().opened!=9||bounded.back().opened!=4)return 44;
        auto last=bounded.front();last.opened=10;flo::upsertRecent(bounded,last);
        if(bounded.size()!=6||bounded.front().opened!=10)return 45;
        // A separate six-cassette group must not evict firmware history.
        for(unsigned n=0;n<9;++n) {
            auto game=external;game.tape={flo::RecentTapeMode::direct,testDir/L"fixture.k7",std::string(63,'b')+char('0'+n)};
            game.opened=n+20;flo::upsertRecent(bounded,std::move(game));
        }
        if(bounded.size()!=12||std::count_if(bounded.begin(),bounded.end(),flo::isTapeRecent)!=6)return 49;
        auto bytes=flo::encodeRecents(bounded);
        if(flo::decodeRecents(bytes).size()!=12||bytes[3]!='2'||bytes.size()>flo::recentFileLimit)return 46;
        bytes.pop_back();rejected=false;try{flo::decodeRecents(bytes);}catch(...){rejected=true;}
        if(!rejected)return 47;
        return 0;
    } catch(const std::exception& error) {
        OutputDebugStringA(error.what());
        try {
            std::ofstream log(std::filesystem::temp_directory_path()/L"recent-smoke-error.txt",std::ios::app);
            log<<error.what()<<"\n";
        } catch(...) {}
        return 48;
    } catch(...) {return 48;}
}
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
        a->captureRecent();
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
int run(HINSTANCE instance,int show,bool smoke,bool silentSmoke=false) {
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
    addMenu(app->menu,L"&Avvio",{{OpenEmbedded,L"PC128 OPEN integrata (predefinita)"},{Demo,L"Demo Tramonto"},{Rom,L"Apri ROM..."},{RomPair,L"Apri due chip ROM..."},{RomExperimental,L"Apri ROM PC128 sperimentale..."},
        {Basic128,L"BASIC 128"},{Basic10,L"BASIC 1.0"},{OpenMonitor,L"Monitor OPEN (M)"},{OpenParams,L"Parametri OPEN (3)"},{Restart,L"Riavvia"},{LoadBin,L"Carica BIN a $3000..."},
        {RememberRom,L"Ricorda ROM esterna"},{LoadBookmark,L"Apri ROM ricordata"},{ForgetRom,L"Dimentica ROM"},{NewWindow,L"Nuova finestra"},
        {External,L"Avvia DCMOTO esterno..."},{Quit,L"Esci"}});
    addMenu(app->menu,L"&Cassetta",{{MountTape,L"Inserisci K7 / K5 / WAV..."},{RunTape,L"Avvia BIN da cassetta..."},
        {AutoTape,L"Avvia nastro in BASIC 1.0"},{ToggleFastTape,L"Caricamento accelerato"},{Play,L"Riproduci"},{Stop,L"Ferma"},{Rewind,L"Riavvolgi"},
        {RecordTape,L"Registra cassetta"},{ExportTape,L"Esporta K7..."},{ExportWav,L"Esporta WAV..."}});
    addMenu(app->menu,L"&Supporti",{{Cart,L"Inserisci cartuccia..."},{Flash,L"BigRom (flash)..."},{BigCpu,L"BigRom (CPU)..."},
        {OpenDisk,L"Inserisci floppy FD / SAP..."},{ExportDisk,L"Esporta floppy..."},{NewDisk,L"Crea floppy vuoto..."},
        {Directory,L"DIR (dal BASIC)"},{Eject,L"Espelli supporti"}});
    addMenu(app->menu,L"S&tati",{{SaveState,L"Salva stato..."},{SaveEncrypted,L"Salva con password..."},{LoadState,L"Carica stato..."},
        {QuickSave,L"Salva in memoria\tF9"},{QuickLoad,L"Ripristina dalla memoria\tF10"},
        {RecentStateSave,L"Salva stato locale"},{RecentStateLoad,L"Ripristina stato locale"},
        {Back5,L"Indietro di 5 fotogrammi"},{Back50,L"Indietro di 1 secondo"}});
    addMenu(app->menu,L"&Visualizza",{{Pause,L"Pausa\tPause"},{StepFrame,L"Avanza di un fotogramma"},
        {Fullscreen,L"Schermo intero\tF11"},{ToggleAudio,L"Audio"},{ToggleCrt,L"Filtro CRT"},{ToggleBorder,L"Cornice emulata (bordi video)"},{ToggleHardwarePalette,L"Palette EF9369 (gamma hardware)"},
        {OutputSettings,L"Regolazioni video e audio..."},{Screenshot,L"Cattura PNG..."},
        {RecordGif,L"Registra GIF..."},{RecordWebm,L"Registra WebM..."},{StopVideo,L"Termina registrazione video"}});
    addMenu(app->menu,L"&Opzioni",{{RecentSessions,L"Recenti..."},{PsgOff,L"SN76489AN: disattivata"},{PsgFE,L"SN76489AN: $A7FE"},{PsgFF,L"SN76489AN: $A7FF"}});
    addMenu(app->menu,L"S&trumenti",{{Keypad,L"Tastiera e joystick virtuali"},{Labs,L"Laboratori"},
        {Debug,L"Debugger 6809E\tF12"},{Paste,L"Incolla testo\tCtrl+V"},{KeyboardJoy,L"Joystick con frecce e spazio"},
        {Pad1Settings,L"Gamepad fisico: porta 1..."},{Pad2Settings,L"Gamepad fisico: porta 2..."}});
    addMenu(app->menu,L"&Demo",{{Demo0,L"Modo 0"},{Demo33,L"Modo 33"},{Demo36,L"Modo 36"},{Demo37,L"Modo 37"},
        {Demo38,L"Modo 38"},{Demo42,L"Modo 42"},{Demo123,L"Modo 123: Tramonto"},
        {Diagnostic,L"Avvia ROM diagnostica"},{ExportDiag,L"Esporta ROM diagnostica..."},{ExampleTape,L"Crea K7 di prova..."}});
    CheckMenuItem(app->menu,ToggleBorder,MF_BYCOMMAND|MF_CHECKED);
    CheckMenuItem(app->menu,ToggleFastTape,MF_BYCOMMAND|MF_CHECKED);
    CheckMenuItem(app->menu,ToggleHardwarePalette,MF_BYCOMMAND|MF_CHECKED);
    app->window=CreateWindowExW(0,windowClass,title,WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,960,640,nullptr,app->menu,instance,app.get());
    if (!app->window) throw std::runtime_error("Impossibile creare la finestra");
    ShowWindow(app->window,smoke?SW_SHOWNOACTIVATE:show);
    if(!smoke) {
        try {app->configureRecents(romBookmark().parent_path()/L"recent-v1.bin");}catch(...){}
        app->bootEmbedded();
    }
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
                try { app->runTick(); }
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
                    if(app->paintCount<8 || app->bufferedCount<8 ||
                        app->bitmap.bmiHeader.biWidth!=flo::borderedWidth ||
                        app->bitmap.bmiHeader.biHeight!=-flo::borderedRows) return 7;
                    const auto beforeCrt=app->bufferedCount;
                    app->crtOn=true;
                    app->frame();
                    if(app->bufferedCount<=beforeCrt ||
                        app->bitmap.bmiHeader.biWidth!=flo::borderedWidth ||
                        app->bitmap.bmiHeader.biHeight!=-flo::borderedRows*2) return 7;
                    runAction(*app,ToggleBorder);
                    if(app->bitmap.bmiHeader.biWidth!=flo::screenWidth ||
                        app->bitmap.bmiHeader.biHeight!=-flo::screenRows*2 ||
                        (GetMenuState(app->menu,ToggleBorder,MF_BYCOMMAND)&MF_CHECKED)) return 7;
                    app->crtOn=false;
                    runAction(*app,ToggleBorder);
                    if(app->bitmap.bmiHeader.biWidth!=flo::borderedWidth ||
                        app->bitmap.bmiHeader.biHeight!=-flo::borderedRows ||
                        !(GetMenuState(app->menu,ToggleBorder,MF_BYCOMMAND)&MF_CHECKED)) return 7;
                    const auto previousWidth=app->paintBuffer.width;
                    const auto buffered=app->bufferedCount;
                    if (!SetWindowPos(app->window,nullptr,0,0,720,520,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)) return 7;
                    app->frame();
                    RECT resized{};
                    GetClientRect(app->window,&resized);
                    if (app->bufferedCount<=buffered || app->paintBuffer.width==previousWidth ||
                        app->paintBuffer.width!=resized.right || app->paintBuffer.height!=resized.bottom) return 7;
                    if(app->paletteProfile!=flo::PaletteProfile::ef9369 ||
                        !(GetMenuState(app->menu,ToggleHardwarePalette,MF_BYCOMMAND)&MF_CHECKED)) return 10;
                    const auto referenceState=flo::encodeState(app->machine);
                    runAction(*app,ToggleHardwarePalette);
                    if(app->paletteProfile!=flo::PaletteProfile::linear ||
                        (GetMenuState(app->menu,ToggleHardwarePalette,MF_BYCOMMAND)&MF_CHECKED) ||
                        flo::encodeState(app->machine)!=referenceState) return 10;
                    runAction(*app,ToggleHardwarePalette);
                    if(app->paletteProfile!=flo::PaletteProfile::ef9369 ||
                        !(GetMenuState(app->menu,ToggleHardwarePalette,MF_BYCOMMAND)&MF_CHECKED)) return 10;
                    if(!app->fastTapeOn || !(GetMenuState(app->menu,ToggleFastTape,MF_BYCOMMAND)&MF_CHECKED)) return 9;
                    runAction(*app,ToggleFastTape);
                    if(app->fastTapeOn || (GetMenuState(app->menu,ToggleFastTape,MF_BYCOMMAND)&MF_CHECKED)) return 9;
                    runAction(*app,ToggleFastTape);
                    if(!app->fastTapeOn || !(GetMenuState(app->menu,ToggleFastTape,MF_BYCOMMAND)&MF_CHECKED)) return 9;
                    if(app->machine.bus.psg.address!=0 || !(GetMenuState(app->menu,PsgOff,MF_BYCOMMAND)&MF_CHECKED))return 24;
                    runAction(*app,PsgFF);
                    if(app->machine.bus.psg.address!=255 || !(GetMenuState(app->menu,PsgFF,MF_BYCOMMAND)&MF_CHECKED))return 24;
                    app->machine.bus.write(0xa7fe,0x90);
                    if(app->machine.bus.psg.started)return 24;
                    app->machine.bus.write(0xa7ff,0x8a);
                    app->machine.bus.write(0xa7ff,0x0f);
                    app->machine.bus.write(0xa7ff,0x90);
                    if(app->machine.bus.psg.tone[0]!=250 || app->machine.bus.psg.attenuation[0]!=0)return 24;
                    runAction(*app,PsgFE);
                    if(app->machine.bus.psg.address!=254 || app->machine.bus.psg.started || !(GetMenuState(app->menu,PsgFE,MF_BYCOMMAND)&MF_CHECKED))return 24;
                    runAction(*app,PsgOff);
                    if(app->machine.bus.psg.address!=0 || app->machine.bus.psg.level()!=0)return 24;
                    if(!silentSmoke) {
                        const bool audioOpened=app->speaker.open();
                        if (app->speaker.active()!=audioOpened) return 5;
                        if (audioOpened) app->runFrame();
                        app->speaker.flush();
                        app->speaker.close();
                        if (app->speaker.active()) return 5;
                    }
                    DestroyWindow(app->window);
                    return flo::selfTest();
                }
            }
            due+=period;
            const auto finished=Clock::now();
            if (due<=finished) due=finished+period;
        }
        const auto wait=std::chrono::ceil<std::chrono::milliseconds>(due-Clock::now());
        MsgWaitForMultipleObjectsEx(0,nullptr,static_cast<DWORD>(std::max<long long>(0,wait.count())),
                                    QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command,int show) {
    if(std::wstring(command)==L"--recent-smoke-test") return smokeRecentSessions();
    if(std::wstring(command)==L"--embedded-smoke-test") {
        try {
            App app; app.bootEmbedded();
            for(unsigned i=0;i<200;++i)app.runFrame(true);
            auto& b=app.machine.bus;
            if(b.firmware.size()!=65536||!app.isOpenRom()||b.model!=flo::Model::pc128) return 20;
            if(b.peek(0x2040)!='O'||b.peek(0x2041)!='P'||b.peek(0x2042)!='N'||b.peek(0x2043)!='1') return 21;
            if(app.machine.bus.audio.enabled) return 22;
            return 0;
        }catch(...){return 23;}
    }
    const bool silentSmoke=std::wstring(command)==L"--smoke-test-silent";
    const bool smoke=silentSmoke || std::wstring(command)==L"--smoke-test";
    try { return run(instance,show,smoke,silentSmoke); }
    catch (const std::exception& e) {
        if (!smoke) MessageBoxA(nullptr,e.what(),"Flo-EMU",MB_ICONERROR|MB_OK);
        return 2;
    }
}

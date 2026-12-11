#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <chrono>
#include <string>
#include "Settings.h"
#include "Stabilizer.h"

#pragma comment(lib, "comctl32.lib")
constexpr UINT WM_TRAY = WM_APP + 1, ID_TRAY_ENABLE = 101, ID_TRAY_SHOW = 102, ID_TRAY_EXIT = 103;
constexpr int ID_ENABLE=200, ID_SMOOTH=201, ID_JITTER=202, ID_RESPONSE=203, ID_ADAPTIVE=204, ID_STARTUP=205, ID_DEFAULTS=206, ID_PROFILE_SAVE=207, ID_PROFILE_LOAD=208, ID_HOTKEY=209;

HINSTANCE gInstance; HWND gWindow; HHOOK gHook; Settings gSettings; Stabilizer gFilter;
bool gEnabled = false, gHavePosition = false;
POINT gLastPoint{};
std::chrono::steady_clock::time_point gLastTime;

void SetText(HWND w, const wchar_t* text) { SetWindowTextW(w, text); }
BYTE ToHotkeyFlags(UINT modifiers) {
    BYTE flags=0; if(modifiers&MOD_ALT) flags|=HOTKEYF_ALT; if(modifiers&MOD_CONTROL) flags|=HOTKEYF_CONTROL; if(modifiers&MOD_SHIFT) flags|=HOTKEYF_SHIFT; return flags;
}
UINT ToRegisterModifiers(BYTE flags) {
    UINT modifiers=0; if(flags&HOTKEYF_ALT) modifiers|=MOD_ALT; if(flags&HOTKEYF_CONTROL) modifiers|=MOD_CONTROL; if(flags&HOTKEYF_SHIFT) modifiers|=MOD_SHIFT; return modifiers;
}
HWND Add(HWND parent, const wchar_t* type, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h) {
    return CreateWindowExW(0, type, text, WS_CHILD|WS_VISIBLE|style, x,y,w,h,parent,(HMENU)(INT_PTR)id,gInstance,nullptr);
}
void AddTray() {
    NOTIFYICONDATAW n{}; n.cbSize=sizeof(n); n.hWnd=gWindow; n.uID=1; n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    n.uCallbackMessage=WM_TRAY; n.hIcon=LoadIconW(nullptr, IDI_APPLICATION); lstrcpynW(n.szTip,L"Mouse Stabilizer",_countof(n.szTip)); Shell_NotifyIconW(NIM_ADD,&n);
}
void RemoveTray() { NOTIFYICONDATAW n{}; n.cbSize=sizeof(n); n.hWnd=gWindow; n.uID=1; Shell_NotifyIconW(NIM_DELETE,&n); }
void UpdateCaption() { SetText(GetDlgItem(gWindow, ID_ENABLE), gEnabled ? L"Stabilization: ON" : L"Stabilization: OFF"); }
void SyncControls() {
    SendMessageW(GetDlgItem(gWindow,ID_SMOOTH), TBM_SETPOS, TRUE, gSettings.smoothing);
    SendMessageW(GetDlgItem(gWindow,ID_JITTER), TBM_SETPOS, TRUE, gSettings.jitter);
    SendMessageW(GetDlgItem(gWindow,ID_RESPONSE), TBM_SETPOS, TRUE, gSettings.responsiveness);
    Button_SetCheck(GetDlgItem(gWindow,ID_ADAPTIVE),gSettings.adaptive?BST_CHECKED:BST_UNCHECKED);
    Button_SetCheck(GetDlgItem(gWindow,ID_STARTUP),gSettings.runAtStartup?BST_CHECKED:BST_UNCHECKED); UpdateCaption();
    SendMessageW(GetDlgItem(gWindow,ID_HOTKEY), HKM_SETHOTKEY, MAKEWORD(gSettings.hotkeyVirtualKey, ToHotkeyFlags(gSettings.hotkeyModifiers)), 0);
}
void ApplyHotkey() {
    const WORD value = LOWORD(SendMessageW(GetDlgItem(gWindow,ID_HOTKEY), HKM_GETHOTKEY, 0, 0));
    const UINT vk = LOBYTE(value), modifiers = ToRegisterModifiers(HIBYTE(value));
    if (!vk) return;
    UnregisterHotKey(gWindow,1);
    if (RegisterHotKey(gWindow,1,modifiers,vk)) { gSettings.hotkeyModifiers=modifiers; gSettings.hotkeyVirtualKey=vk; }
    else RegisterHotKey(gWindow,1,gSettings.hotkeyModifiers,gSettings.hotkeyVirtualKey);
}
void SendRelative(LONG dx, LONG dy) {
    if (!dx && !dy) return;
    INPUT input{}; input.type=INPUT_MOUSE; input.mi.dx=dx; input.mi.dy=dy; input.mi.dwFlags=MOUSEEVENTF_MOVE;
    SendInput(1,&input,sizeof(input));
}
LRESULT CALLBACK MouseHook(int code, WPARAM message, LPARAM data) {
    if (code != HC_ACTION || message != WM_MOUSEMOVE) return CallNextHookEx(gHook,code,message,data);
    auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(data);
    if (info->flags & LLMHF_INJECTED) return CallNextHookEx(gHook,code,message,data);
    if (!gEnabled) { gHavePosition=false; return CallNextHookEx(gHook,code,message,data); }
    const auto now=std::chrono::steady_clock::now();
    if (!gHavePosition) { gLastPoint=info->pt; gLastTime=now; gHavePosition=true; return CallNextHookEx(gHook,code,message,data); }
    const double dt=std::chrono::duration<double>(now-gLastTime).count();
    const LONG dx=info->pt.x-gLastPoint.x, dy=info->pt.y-gLastPoint.y;
    gLastPoint=info->pt; gLastTime=now;
    PointDelta corrected=gFilter.Process(dx,dy,dt,gSettings);
    SendRelative(static_cast<LONG>(corrected.x),static_cast<LONG>(corrected.y));
    return 1; // block the original physical move: injected move is the sole output
}
void Toggle() { gEnabled=!gEnabled; gFilter.Reset(); gHavePosition=false; UpdateCaption(); }
void ShowMenu() {
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING|(gEnabled?MF_CHECKED:0),ID_TRAY_ENABLE,L"Enable stabilization");
    AppendMenuW(menu,MF_STRING,ID_TRAY_SHOW,L"Show control panel"); AppendMenuW(menu,MF_SEPARATOR,0,nullptr); AppendMenuW(menu,MF_STRING,ID_TRAY_EXIT,L"Exit");
    POINT p; GetCursorPos(&p); SetForegroundWindow(gWindow); TrackPopupMenu(menu,TPM_RIGHTBUTTON,p.x,p.y,0,gWindow,nullptr); DestroyMenu(menu);
}
LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch(msg) {
    case WM_CREATE: {
        Add(h,L"STATIC",L"Real-time physical mouse stabilization",0,0,18,16,330,20);
        Add(h,L"BUTTON",L"Stabilization: OFF",BS_PUSHBUTTON,ID_ENABLE,18,45,180,32);
        Add(h,L"STATIC",L"Smoothing strength",0,0,18,96,150,20); Add(h,TRACKBAR_CLASSW,L"",TBS_AUTOTICKS,ID_SMOOTH,170,90,175,30);
        Add(h,L"STATIC",L"Micro-jitter reduction",0,0,18,137,150,20); Add(h,TRACKBAR_CLASSW,L"",TBS_AUTOTICKS,ID_JITTER,170,131,175,30);
        Add(h,L"STATIC",L"Responsiveness",0,0,18,178,150,20); Add(h,TRACKBAR_CLASSW,L"",TBS_AUTOTICKS,ID_RESPONSE,170,172,175,30);
        for (int id : {ID_SMOOTH,ID_JITTER,ID_RESPONSE}) { SendMessageW(GetDlgItem(h,id),TBM_SETRANGE,TRUE,MAKELONG(0,100)); SendMessageW(GetDlgItem(h,id),TBM_SETTICFREQ,10,0); }
        Add(h,L"BUTTON",L"Use adaptive filtering",BS_AUTOCHECKBOX,ID_ADAPTIVE,18,218,190,25);
        Add(h,L"BUTTON",L"Launch when I sign in",BS_AUTOCHECKBOX,ID_STARTUP,18,247,190,25);
        Add(h,L"STATIC",L"Emergency toggle hotkey",0,0,18,282,150,20); Add(h,HOTKEY_CLASSW,L"",0,ID_HOTKEY,190,278,155,24);
        Add(h,L"BUTTON",L"Restore defaults",BS_PUSHBUTTON,ID_DEFAULTS,18,320,120,28);
        Add(h,L"BUTTON",L"Save profile",BS_PUSHBUTTON,ID_PROFILE_SAVE,150,320,95,28);
        Add(h,L"BUTTON",L"Load profile",BS_PUSHBUTTON,ID_PROFILE_LOAD,255,320,95,28);
        gSettings.Load(AppDataPath()); SyncControls(); AddTray(); RegisterHotKey(h,1,gSettings.hotkeyModifiers,gSettings.hotkeyVirtualKey); return 0;
    }
    case WM_HSCROLL: { HWND c=(HWND)lp; if (c==GetDlgItem(h,ID_SMOOTH))gSettings.smoothing=(int)SendMessageW(c,TBM_GETPOS,0,0); if(c==GetDlgItem(h,ID_JITTER))gSettings.jitter=(int)SendMessageW(c,TBM_GETPOS,0,0); if(c==GetDlgItem(h,ID_RESPONSE))gSettings.responsiveness=(int)SendMessageW(c,TBM_GETPOS,0,0); return 0; }
    case WM_COMMAND:
        switch(LOWORD(wp)) { case ID_ENABLE: case ID_TRAY_ENABLE: Toggle(); break; case ID_TRAY_SHOW: ShowWindow(h,SW_RESTORE); SetForegroundWindow(h); break;
        case ID_DEFAULTS: gSettings=Settings::Defaults(); SyncControls(); break; case ID_PROFILE_SAVE: gSettings.Save(AppDataPath()); break; case ID_PROFILE_LOAD: gSettings.Load(AppDataPath()); SyncControls(); break;
        case ID_ADAPTIVE: gSettings.adaptive=Button_GetCheck(GetDlgItem(h,ID_ADAPTIVE))==BST_CHECKED; break;
        case ID_HOTKEY: if (HIWORD(wp)==EN_CHANGE) ApplyHotkey(); break;
        case ID_STARTUP: gSettings.runAtStartup=Button_GetCheck(GetDlgItem(h,ID_STARTUP))==BST_CHECKED; SetStartup(gSettings.runAtStartup); break;
        case ID_TRAY_EXIT: DestroyWindow(h); break; } return 0;
    case WM_HOTKEY: Toggle(); return 0;
    case WM_TRAY: if (lp==WM_RBUTTONUP) ShowMenu(); else if(lp==WM_LBUTTONDBLCLK){ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);} return 0;
    case WM_CLOSE: ShowWindow(h,SW_HIDE); return 0;
    case WM_DESTROY: gSettings.Save(AppDataPath()); if(gHook)UnhookWindowsHookEx(gHook); RemoveTray(); UnregisterHotKey(h,1); PostQuitMessage(0); return 0;
    } return DefWindowProcW(h,msg,wp,lp);
}
int APIENTRY wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show) {
    gInstance=instance; INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_BAR_CLASSES}; InitCommonControlsEx(&cc);
    WNDCLASSW wc{}; wc.hInstance=instance; wc.lpszClassName=L"MouseStabilizerWindow"; wc.lpfnWndProc=WindowProc; wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1); RegisterClassW(&wc);
    gWindow=CreateWindowExW(0,wc.lpszClassName,L"Mouse Stabilizer",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,385,415,nullptr,nullptr,instance,nullptr);
    if(!gWindow) return 1; gHook=SetWindowsHookExW(WH_MOUSE_LL,MouseHook,instance,0); if(!gHook){MessageBoxW(gWindow,L"Could not install the mouse hook.",L"Mouse Stabilizer",MB_ICONERROR);return 2;}
    ShowWindow(gWindow,show); MSG m; while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);} return 0;
}

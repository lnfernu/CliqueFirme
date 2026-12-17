/* Windows x64. The input thread owns the hook, drag timers and filter state. */
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include "filter.h"
#include "recuperacao.h"
#include "saude.h"
enum { TRAY = WM_APP+1, NORMAL=80, PAUSE=101, HOLD=102, RIGHT=103, QUIT=104 };
static HWND window,inputWindow;
static HANDLE inputReady, stopEvent, inputThread, watchdogReady, watchdogThread, shutdownComplete;
static volatile LONG bypass=1, heartbeat, watchdogOK, stopping;
static BOOL emergencyKey;
static volatile LONG repairs, received[2], accepted[2], blocked[2], deferred[2];
static volatile LONG hookSeen, hookEpochSeen, hookLastTick, rawPackets, hookRestarts, releaseErrors, lateMerges, rawOK, hookSuspect, pointerBlocked;
static HookHealth health;
static DWORD nextRearm;
typedef struct {DWORD leftMs,rightMs,releaseMs,rightOn,dragOn,off,pointerOn,radius;} Settings;
static Settings active;
static HINSTANCE module;
static UINT gapRight=80, releaseGap=35;
static HHOOK hook;
static NOTIFYICONDATAA tray;
static UINT recreated, gap=80, right, hold, paused;
static const char key[]="Software\\CliqueFirme";
static Button buttons[2];
#include "ponteiro.h"
static POINT origins[2];
static unsigned releaseRetries[2];
static int dragX=4,dragY=4;
static int moved(POINT a,POINT b){
    long long dx=(long long)a.x-b.x,dy=(long long)a.y-b.y;
    return dx>=dragX || dx<=-dragX || dy>=dragY || dy<=-dragY;
}
static void readDragSize(void){
    int x=GetSystemMetrics(SM_CXDRAG),y=GetSystemMetrics(SM_CYDRAG);
    dragX=x>0?x:4;dragY=y>0?y:4;
}
static void copy(char *d,const char *s){while((*d++=*s++)){}}
static DWORD readOpt(const char *name,DWORD fallback){
    DWORD v=0,n=sizeof(v),type=0;
    return SHGetValueA(HKEY_CURRENT_USER,key,name,&type,&v,&n)==0 && type==REG_DWORD && n==4?v:fallback;
}

static int validMs(unsigned n){return n>=1 && n<=500;}
static void loadSettings(void){
    Settings s={0}; DWORD type=0,n=sizeof(s);
    int valid=SHGetValueA(HKEY_CURRENT_USER,key,"Painel2",&type,&s,&n)==0 &&
        type==REG_BINARY && n==sizeof(s) && s.radius>=1 && s.radius<=8;
    if(!valid){
        s=(Settings){0};n=6*sizeof(DWORD);
        valid=SHGetValueA(HKEY_CURRENT_USER,key,"Painel1",&type,&s,&n)==0 &&
            type==REG_BINARY && n==6*sizeof(DWORD);
    }
    if(valid && validMs(s.leftMs) &&
       validMs(s.rightMs) && validMs(s.releaseMs)){
        gap=s.leftMs; gapRight=s.rightMs; releaseGap=s.releaseMs;
        right=!!s.rightOn; hold=!!s.dragOn; paused=!!s.off;
        if(s.radius>=1 && s.radius<=8){stabilize=!!s.pointerOn;jitterRadius=s.radius;}
    }else{
        gap=readOpt("Intervalo",NORMAL); if(!validMs(gap))gap=NORMAL;
        gapRight=gap; releaseGap=readOpt("Intervalo",35); if(!validMs(releaseGap))releaseGap=35;
        hold=readOpt("Arraste",0)==1; right=readOpt("Direito",0)==1;
    }
}

/* All drag state is owned by the input thread. No timer or injection in hook. */
static void requestStop(void);
static int allowed(void){
    return !InterlockedCompareExchange(&stopping,0,0) &&
           !InterlockedCompareExchange(&bypass,0,0);
}
static unsigned count(volatile LONG *v){return (unsigned)InterlockedCompareExchange(v,0,0);}
static int anyHeld(void){
    return ((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON)|
        GetAsyncKeyState(VK_MBUTTON)|GetAsyncKeyState(VK_XBUTTON1)|
        GetAsyncKeyState(VK_XBUTTON2))&0x8000)!=0;
}
static void finishRelease(int b,int flush){
    Button *state=&buttons[b];
    if(!state->pending)return;
    INPUT edge={0};edge.type=INPUT_MOUSE;
    edge.mi.dwFlags=b?MOUSEEVENTF_RIGHTUP:MOUSEEVENTF_LEFTUP;
    if(SendInput(1,&edge,sizeof(edge))==1){
        buttonFinished(state,1);releaseRetries[b]=0;return;
    }
    InterlockedIncrement(&releaseErrors);
    if(!flush && releaseRetries[b]++<2){
        state->started=GetTickCount();state->delay=20;return;
    }
    buttonFinished(state,0);releaseRetries[b]=0;
}
static void serviceReleases(void){
    DWORD now=GetTickCount();
    for(int i=0;i<2;i++)if(buttonDue(&buttons[i],now))finishRelease(i,0);
}
static void flushReleases(void){for(int i=0;i<2;i++)finishRelease(i,1);}
static DWORD inputWait(void){
    DWORD now=GetTickCount(), wait=100;
    for(int i=0;i<2;i++)if(buttons[i].pending){
        DWORD elapsed=now-buttons[i].started;
        DWORD left=elapsed>=buttons[i].delay?0:buttons[i].delay-elapsed;
        if(left<wait)wait=left;
    }
    return wait;
}
static LRESULT CALLBACK mouse(int code,WPARAM message,LPARAM param){
    if(code==HC_ACTION && allowed() && !active.off){
        const MSLLHOOKSTRUCT *m=(const MSLLHOOKSTRUCT*)param;
        if(m->flags&LLMHF_INJECTED){resetPointer();goto pass;}
        InterlockedIncrement(&hookSeen);InterlockedIncrement(&hookEpochSeen);InterlockedExchange(&hookLastTick,(LONG)GetTickCount());
        if(message==WM_MOUSEMOVE){
            if(active.dragOn)for(int i=0;i<2;i++)
                if(buttons[i].down && !buttons[i].dragging && !buttons[i].pending &&
                   moved(m->pt,origins[i]))buttons[i].dragging=1;
            if(active.pointerOn && suppressMove(m) && allowed()){InterlockedIncrement(&pointerBlocked);return 1;}
            goto pass;
        }
        resetPointer();
        int b=(message==WM_RBUTTONDOWN || message==WM_RBUTTONUP);
        int press=(message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN);
        if((!b || active.rightOn) && (press || message==WM_LBUTTONUP || message==WM_RBUTTONUP)){
            Button *state=&buttons[b];
            InterlockedIncrement(&received[b]);
            int result=buttonEdge(state,press,m->time,GetTickCount(),
                b?active.rightMs:active.leftMs,active.dragOn,active.releaseMs);
            if(result==CF_PASS || result==CF_RECOVER){
                if(press)origins[b]=m->pt;
                InterlockedIncrement(&accepted[b]);
            }else if(allowed()){
                InterlockedIncrement(&blocked[b]);
                if(result==CF_DEFER){releaseRetries[b]=0;InterlockedIncrement(&deferred[b]);}
                if(result==CF_MERGE || result==CF_LATE)releaseRetries[b]=0;
                if(result==CF_LATE)InterlockedIncrement(&lateMerges);
                if(result==CF_REPEAT || result==CF_MERGE || result==CF_LATE ||
                   (press && result==CF_BLOCK && !state->ignored))InterlockedIncrement(&repairs);
                return 1;
            }
        }
    }
pass:
    return CallNextHookEx(hook,code,message,param);
}
/* Passive corroboration + bounded rearm at idle. No injected probe events. */
static void watchHook(void){
    if(active.off || !allowed() || !count(&rawOK))return;
    DWORD now=GetTickCount();
    int suspect=healthCheck(&health,count(&hookSeen),now);
    InterlockedExchange(&hookSuspect,suspect);
    if(!suspect || anyHeld() || buttons[0].pending || buttons[1].pending ||
       (nextRearm && (LONG)(now-nextRearm)<0))return;
    InterlockedExchange(&bypass,1);
    if(hook && !UnhookWindowsHookEx(hook) && GetLastError()!=ERROR_INVALID_HOOK_HANDLE){
        requestStop();return;
    }
    hook=0;
    for(int i=0;i<2;i++){buttons[i]=(Button){0};releaseRetries[i]=0;}
    resetPointer();
    hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
    if(!hook){requestStop();return;}
    InterlockedIncrement(&hookRestarts);InterlockedExchange(&hookSuspect,0);
    InterlockedExchange(&hookEpochSeen,0);
    healthReset(&health,count(&hookSeen));
    nextRearm=now+5000;
    if(!InterlockedCompareExchange(&stopping,0,0))InterlockedExchange(&bypass,0);
}
enum { TRAY_RETRY = 3 };
static void addTrayIcon(HWND w){
    if(Shell_NotifyIconA(NIM_ADD,&tray)){
        KillTimer(w,TRAY_RETRY);
    }else{
        SetTimer(w,TRAY_RETRY,2000,0);
    }
}
static const char *engineStatus(void){
    if(paused)return "Pausado";
    if(count(&hookSuspect))return "Hook sob suspeita";
    if(!count(&hookEpochSeen))return "Aguardando eventos";
    if(!count(&rawOK))return "Monitor limitado (sem Raw Input)";
    if(GetTickCount()-count(&hookLastTick)>5000)return "Sem evento recente";
    return "Hook observado";
}
static void tip(void){
    char next[64];wsprintfA(next,"Clique Firme - %s",engineStatus());
    if(!lstrcmpA(tray.szTip,next))return;
    copy(tray.szTip,next);
    Shell_NotifyIconA(NIM_MODIFY,&tray);
}
enum { INPUT_CONFIG=WM_APP+8, INPUT_METRICS, SAFETY_CLOSE };
static void requestStop(void){
    InterlockedExchange(&stopping,1);
    InterlockedExchange(&bypass,1);
    if(stopEvent)SetEvent(stopEvent);
}
static void stopInput(void){
    InterlockedExchange(&bypass,1);
    flushReleases();
    resetPointer();
    if(hook){
        if(UnhookWindowsHookEx(hook))hook=0;
        else OutputDebugStringA("CliqueFirme: UnhookWindowsHookEx failed; exiting\n");
    }
}
static LRESULT CALLBACK inputProc(HWND w,UINT msg,WPARAM a,LPARAM l){
    if(msg==WM_INPUT){
        RAWINPUT data;UINT bytes=sizeof(data);
        if(GetRawInputData((HRAWINPUT)l,RID_INPUT,&data,&bytes,sizeof(RAWINPUTHEADER))!=(UINT)-1 &&
            data.header.dwType==RIM_TYPEMOUSE && (data.data.mouse.usButtonFlags&
            (RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_LEFT_BUTTON_UP|RI_MOUSE_RIGHT_BUTTON_DOWN|
             RI_MOUSE_RIGHT_BUTTON_UP|RI_MOUSE_MIDDLE_BUTTON_DOWN|RI_MOUSE_MIDDLE_BUTTON_UP|
             RI_MOUSE_BUTTON_4_DOWN|RI_MOUSE_BUTTON_4_UP|RI_MOUSE_BUTTON_5_DOWN|RI_MOUSE_BUTTON_5_UP))){
            InterlockedIncrement(&rawPackets);
            if(allowed())healthRaw(&health,count(&hookSeen),GetTickCount());
        }
        return DefWindowProcA(w,msg,a,l);
    }
    if(msg==INPUT_CONFIG){
        Settings next={LOWORD(a),HIWORD(a),LOWORD(l),(l>>16)&1,(l>>17)&1,(l>>18)&1,(l>>19)&1,(l>>20)&15};
        if(InterlockedCompareExchange(&stopping,0,0) || !validMs(next.leftMs) ||
           !validMs(next.rightMs) || !validMs(next.releaseMs) || next.radius<1 || next.radius>8)return 0;
        InterlockedExchange(&bypass,1);
        if(next.off || !next.dragOn || (active.rightOn!=next.rightOn))flushReleases();
        resetPointer();
        if(InterlockedCompareExchange(&stopping,0,0))return 0;
        /* Configuration changes may happen during a physical press. Preserve
           ignored/down state so a matching up is still processed when active.
           On pause or resume, discard old state and always pass unmatched ups. */
        for(int i=0;i<2;i++){
            if(active.off || next.off || (i==1 && active.rightOn!=next.rightOn)){
                buttons[i]=(Button){0};releaseRetries[i]=0;
            }
            if(!next.dragOn && !buttons[i].pending)buttons[i].dragging=0;
        }
        InterlockedExchange(&bypass,1);
        if(next.off && hook){
            if(!UnhookWindowsHookEx(hook)){requestStop();return 0;}
            hook=0;
        }else if(!next.off && !hook){
            hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
            if(!hook){requestStop();return 0;}
        }
        if(active.off!=next.off){
            healthReset(&health,count(&hookSeen));InterlockedExchange(&hookEpochSeen,0);
            InterlockedExchange(&hookSuspect,0);
        }
        active=next;
        if(InterlockedCompareExchange(&stopping,0,0))return 0;
        InterlockedExchange(&bypass,next.off?1:0);
        if(InterlockedCompareExchange(&stopping,0,0)){InterlockedExchange(&bypass,1);return 0;}
        return 1;
    }
    if(msg==INPUT_METRICS){readDragSize();return 0;}
    return DefWindowProcA(w,msg,a,l);
}
static DWORD WINAPI runInput(void *unused){
    (void)unused;
    WNDCLASSA wc={0};
    wc.lpfnWndProc=inputProc;wc.hInstance=module;wc.lpszClassName="CliqueFirme.Input";
    if(RegisterClassA(&wc))
        inputWindow=CreateWindowExA(0,wc.lpszClassName,"",0,0,0,0,0,HWND_MESSAGE,0,module,0);
    if(inputWindow){
        readDragSize();
        RAWINPUTDEVICE rid={1,2,RIDEV_INPUTSINK,inputWindow};
        InterlockedExchange(&rawOK,RegisterRawInputDevices(&rid,1,sizeof(rid))?1:0);
        healthReset(&health,count(&hookSeen));
        if(!active.off){
            hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
            if(!hook)requestStop();
            else if(!InterlockedCompareExchange(&stopping,0,0))InterlockedExchange(&bypass,0);
        }
    }
    InterlockedIncrement(&heartbeat);
    SetEvent(inputReady);
    if(inputWindow){
        MSG msg;
        for(;;){
            InterlockedIncrement(&heartbeat);
            serviceReleases();watchHook();
            DWORD r=MsgWaitForMultipleObjects(1,&stopEvent,FALSE,inputWait(),QS_ALLINPUT);
            if(r==WAIT_OBJECT_0 || r==WAIT_FAILED)break;
            for(unsigned n=0;n<64 && PeekMessageA(&msg,0,0,0,PM_REMOVE);n++){
                if(msg.message==WM_QUIT){requestStop();break;}
                DispatchMessageA(&msg);
                serviceReleases();
                if(InterlockedCompareExchange(&stopping,0,0))break;
            }
            if(InterlockedCompareExchange(&stopping,0,0))break;
        }
    }
    requestStop();
    stopInput();
    if(inputWindow)DestroyWindow(inputWindow);
    return 0;
}
/* Independent of the UI and mouse hook. No automatic relaunch. */
static DWORD WINAPI runWatchdog(void *unused){
    (void)unused;
    MSG msg;PeekMessageA(&msg,0,0,0,PM_NOREMOVE);
    emergencyKey=RegisterHotKey(0,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F11);
    InterlockedExchange(&watchdogOK,emergencyKey?1:0);
    SetEvent(watchdogReady);
    if(!emergencyKey)return 1;
    InputMonitor monitor={InterlockedCompareExchange(&heartbeat,0,0),0};
    for(;;){
        DWORD r=MsgWaitForMultipleObjects(1,&stopEvent,FALSE,250,QS_ALLINPUT);
        if(r==WAIT_OBJECT_0)break;
        if(r==WAIT_FAILED){requestStop();break;}
        for(unsigned n=0;n<64 && PeekMessageA(&msg,0,0,0,PM_REMOVE);n++){
            if(msg.message==WM_HOTKEY && msg.wParam==1){requestStop();break;}
        }
        if(InterlockedCompareExchange(&stopping,0,0))break;
        if(WaitForSingleObject(inputReady,0)==WAIT_OBJECT_0){
            LONG now=InterlockedCompareExchange(&heartbeat,0,0);
            if(stalled(&monitor,now,r==WAIT_TIMEOUT)){requestStop();break;}
        }
    }
    UnregisterHotKey(0,1);
    if(window)PostMessageA(window,SAFETY_CLOSE,0,0);
    /* Give normal shutdown time; emergency fallback does not promise to
       resolve a kernel-mode hang or pending kernel I/O. */
    if(WaitForSingleObject(shutdownComplete,3000)==WAIT_OBJECT_0)return 0;
    TerminateProcess(GetCurrentProcess(),2);
    return 2;
}
#include "painel.h"
static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM l){
    if(msg==WM_SETTINGCHANGE && inputReady && inputWindow)PostMessageA(inputWindow,INPUT_METRICS,0,0);
    if(themeReady){
        if(msg==WM_ERASEBKGND){paintBackground(w,(HDC)a);return 1;}
        if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN || msg==WM_CTLCOLOREDIT)
            return controlColor(msg,(HDC)a,(HWND)l);
        if(msg==WM_DRAWITEM && (a==APPLY || a==2)){paintAction((DRAWITEMSTRUCT*)l);return 1;}
        if(msg==WM_THEMECHANGED || msg==WM_SETTINGCHANGE || msg==WM_SYSCOLORCHANGE || msg==WM_DWMCOLORIZATIONCOLORCHANGED){
            updateTheme(w);RedrawWindow(w,0,0,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
        }
    }
    if(msg==OPEN_PANEL || (msg==TRAY && l==WM_LBUTTONUP)){showPanel();return 0;}
    if(msg==TRAY && (l==WM_RBUTTONUP || l==WM_CONTEXTMENU)){menu();return 0;}
    if(msg==WM_CLOSE || msg==SAFETY_CLOSE){requestStop();DestroyWindow(w);return 0;}
    if(msg==WM_QUERYENDSESSION)return TRUE;
    if(msg==WM_ENDSESSION && a){requestStop();DestroyWindow(w);return 0;}
    if(msg==WM_SIZE && a==SIZE_MINIMIZED){ShowWindow(w,SW_HIDE);return 0;}
    if(msg==WM_COMMAND){
        switch((UINT)a & 65535){
        case 1: case APPLY: applyPanel();return 0;
        case STARTUP: changeStartup();return 0;
        case 2: ShowWindow(w,SW_HIDE);return 0;
        case TEST_CLICK: if(HIWORD(a)==BN_CLICKED){++testClicks;updateDiagnostics();}return 0;
        case TEST_RESET: testClicks=0;updateDiagnostics();return 0;
        }
    }
    if(msg==WM_TIMER && a==DIAG_TIMER){tip();if(panelBuilt && IsWindowVisible(w))updateDiagnostics();return 0;}
    if((msg==WM_TIMER && a==TRAY_RETRY) || (recreated && msg==recreated)){
        addTrayIcon(w);return 0;
    }
    if(msg==WM_DESTROY){
        if(bodyFont)DeleteObject(bodyFont);
        if(titleFont)DeleteObject(titleFont);
        requestStop();
        Shell_NotifyIconA(NIM_DELETE,&tray);PostQuitMessage(0);return 0;
    }
    return DefWindowProcA(w,msg,a,l);
}
void start(void){
    HANDLE mutex=CreateMutexA(0,FALSE,"Local\\CliqueFirme.Singleton.v1");
    if(!mutex){ExitProcess(1);return;}
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        HWND existing=FindWindowA("CliqueFirme.Painel",0);
        if(existing && !silentLaunch())PostMessageA(existing,OPEN_PANEL,0,0);
        if(!existing && !silentLaunch())MessageBoxA(0,"Encerre a versao anterior pelo icone e abra novamente.","Clique Firme",0);
        ExitProcess(0);
    }
    loadSettings();
    module=GetModuleHandleA(0);
    WNDCLASSA wc={0}; wc.lpfnWndProc=proc;wc.hInstance=module;wc.lpszClassName="CliqueFirme.Painel";
    wc.hIcon=LoadIconA(module,MAKEINTRESOURCEA(101));
    wc.hCursor=LoadCursorA(0,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    RegisterClassA(&wc);
    window=CreateWindowExA(0,wc.lpszClassName,"Clique Firme",WS_CLIPCHILDREN|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
        CW_USEDEFAULT,CW_USEDEFAULT,484,720,0,0,module,0);
    recreated=RegisterWindowMessageA("TaskbarCreated");
    tray.cbSize=sizeof(tray);tray.hWnd=window;tray.uID=1;tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.uCallbackMessage=TRAY;tray.hIcon=(HICON)LoadImageA(module,MAKEINTRESOURCEA(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);copy(tray.szTip,paused?"Clique Firme - pausado":"Clique Firme - ativo");
    active=(Settings){gap,gapRight,releaseGap,right,hold,paused,stabilize,jitterRadius};
    inputReady=CreateEventA(0,TRUE,FALSE,0);
    stopEvent=CreateEventA(0,TRUE,FALSE,0);
    watchdogReady=CreateEventA(0,TRUE,FALSE,0);
    shutdownComplete=CreateEventA(0,TRUE,FALSE,0);
    if(window && inputReady && stopEvent && watchdogReady && shutdownComplete)
        watchdogThread=CreateThread(0,0,runWatchdog,0,0,0);
    if(watchdogThread && WaitForSingleObject(watchdogReady,2000)==WAIT_OBJECT_0 &&
       InterlockedCompareExchange(&watchdogOK,0,0))
        inputThread=CreateThread(0,0,runInput,0,0,0);
    if(!inputThread || WaitForSingleObject(inputReady,3000)!=WAIT_OBJECT_0 || !inputWindow ||
       InterlockedCompareExchange(&stopping,0,0)){
        requestStop();
        Shell_NotifyIconA(NIM_DELETE,&tray);
        if(inputThread && WaitForSingleObject(inputThread,1000)!=WAIT_OBJECT_0){
            TerminateProcess(GetCurrentProcess(),1);
            return;
        }
        if(!silentLaunch())MessageBoxA(0,"Filtro nao iniciou. Verifique se Ctrl+Alt+F11 esta disponivel.","Clique Firme",MB_ICONERROR);
        ExitProcess(1);
    }
    addTrayIcon(window);SetTimer(window,DIAG_TIMER,500,0);tip();
    if(!silentLaunch())showPanel();
    MSG msg;
    while(GetMessageA(&msg,0,0,0)>0){if(!IsWindowVisible(window)||!IsDialogMessageA(window,&msg)){TranslateMessage(&msg);DispatchMessageA(&msg);}}
    requestStop();
    if(WaitForSingleObject(inputThread,1500)!=WAIT_OBJECT_0){
        TerminateProcess(GetCurrentProcess(),2);
        return;
    }
    SetEvent(shutdownComplete);
    if(WaitForSingleObject(watchdogThread,1000)!=WAIT_OBJECT_0){
        TerminateProcess(GetCurrentProcess(),2);return;
    }
    CloseHandle(inputThread);CloseHandle(watchdogThread);
    CloseHandle(inputReady);CloseHandle(stopEvent);CloseHandle(watchdogReady);CloseHandle(shutdownComplete);
    if(mutex)CloseHandle(mutex);
    ExitProcess(0);
}

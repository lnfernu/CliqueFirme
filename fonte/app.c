/* Windows x64. The input thread owns the hook, drag timers and filter state. */
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include "filter.h"
#include "recuperacao.h"
enum { TRAY = WM_APP+1, NORMAL=35, PAUSE=101, HOLD=102, RIGHT=103, QUIT=104 };
static HWND window,inputWindow;
static HANDLE inputReady, stopEvent, inputThread, watchdogReady, watchdogThread, shutdownComplete;
static volatile LONG bypass=1, heartbeat, watchdogOK, stopping;
static BOOL emergencyKey;
static volatile LONG repairs;
typedef struct {DWORD leftMs,rightMs,releaseMs,rightOn,dragOn,off,pointerOn,radius;} Settings;
static Settings active;
static HINSTANCE module;
static UINT gapRight=35, releaseGap=35;
static HHOOK hook;
static NOTIFYICONDATAA tray;
static UINT recreated, gap=35, right, hold, paused;
static const char key[]="Software\\CliqueFirme";
static Button buttons[2];
#include "ponteiro.h"
typedef struct { int pending; DWORD released, started, delay; } Release;
static Release releases[2];
static int recovering[2];
typedef struct {POINT origin, lastUp; int dragging;} Motion;
static Motion motion[2];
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
        n=6*sizeof(DWORD);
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
        gapRight=releaseGap=gap;
        hold=readOpt("Arraste",0)==1; right=readOpt("Direito",0)==1;
    }
}

/* All drag state is owned by the input thread. No timer or injection in hook. */
static void requestStop(void);
static int allowed(void){
    return !InterlockedCompareExchange(&stopping,0,0) &&
           !InterlockedCompareExchange(&bypass,0,0);
}
static void clearPending(int b){releases[b].pending=0;}
static void finishRelease(int b){
    if(!releases[b].pending)return;
    INPUT edge={0};edge.type=INPUT_MOUSE;
    edge.mi.dwFlags=b?MOUSEEVENTF_RIGHTUP:MOUSEEVENTF_LEFTUP;
    DWORD released=releases[b].released;
    clearPending(b);
    if(SendInput(1,&edge,sizeof(edge))!=1){
        /* Forward this button until Windows receives a physical up. */
        buttons[b]=(Button){0};
        recovering[b]=1;
        return;
    }
    buttons[b].down=0;buttons[b].cooldown=1;buttons[b].lastUp=released;
}
static void serviceReleases(void){
    DWORD now=GetTickCount();
    for(int i=0;i<2;i++)if(releases[i].pending &&
        now-releases[i].started>=releases[i].delay)finishRelease(i);
}
static void flushReleases(void){for(int i=0;i<2;i++)finishRelease(i);}
static DWORD inputWait(void){
    DWORD now=GetTickCount(), wait=100;
    for(int i=0;i<2;i++)if(releases[i].pending){
        DWORD elapsed=now-releases[i].started;
        DWORD left=elapsed>=releases[i].delay?0:releases[i].delay-elapsed;
        if(left<wait)wait=left;
    }
    return wait;
}
static LRESULT CALLBACK mouse(int code,WPARAM message,LPARAM param){
    if(code==HC_ACTION && allowed() && !active.off){
        const MSLLHOOKSTRUCT *m=(const MSLLHOOKSTRUCT*)param;
        if(m->flags&LLMHF_INJECTED)goto pass;
        if(message==WM_MOUSEMOVE){
            if(active.dragOn)for(int i=0;i<2;i++)
                if(buttons[i].down && !motion[i].dragging && !releases[i].pending &&
                   moved(m->pt,motion[i].origin))motion[i].dragging=1;
            if(active.pointerOn && suppressMove(m) && allowed())return 1;
            goto pass;
        }
        resetPointer();
        int b=(message==WM_RBUTTONDOWN || message==WM_RBUTTONUP);
        int press=(message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN);
        if((!b || active.rightOn) && (press || message==WM_LBUTTONUP || message==WM_RBUTTONUP)){
            Button *state=&buttons[b]; Release *r=&releases[b];
            if(passUntilUp(&recovering[b],press))goto pass;
            if(active.dragOn && press && r->pending){
                /* A late deadline must not keep merging new presses indefinitely. */
                if(GetTickCount()-r->started>=r->delay){
                    clearPending(b);
                    *state=(Button){0};
                    recovering[b]=1;
                    goto pass;
                }
                clearPending(b);InterlockedIncrement(&repairs);
                if(allowed())return 1;
                goto pass;
            }
            if(active.dragOn && !press && state->down && motion[b].dragging){
                if(r->pending){if(allowed())return 1;goto pass;}
                motion[b].lastUp=m->pt;
                r->released=m->time;r->started=GetTickCount();r->delay=active.releaseMs;
                r->pending=1;
                if(allowed())return 1;
                clearPending(b);goto pass;
            }
            if(press && state->cooldown && moved(m->pt,motion[b].lastUp))state->cooldown=0;
            int ignored=state->ignored;
            if(filter(state,press,m->time,b?active.rightMs:active.leftMs)){
                if(press && !ignored)InterlockedIncrement(&repairs);
                if(allowed())return 1;
            }else if(press){motion[b].origin=m->pt;motion[b].dragging=0;}
            else motion[b].lastUp=m->pt;
        }
    }
pass:
    return CallNextHookEx(hook,code,message,param);
}
enum { TRAY_RETRY = 3 };
static void addTrayIcon(HWND w){
    if(Shell_NotifyIconA(NIM_ADD,&tray)){
        KillTimer(w,TRAY_RETRY);
    }else{
        SetTimer(w,TRAY_RETRY,2000,0);
    }
}
static void tip(void){
    copy(tray.szTip,paused?"Clique Firme - pausado":"Clique Firme - ativo");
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
    if(msg==INPUT_CONFIG){
        Settings next={LOWORD(a),HIWORD(a),LOWORD(l),(l>>16)&1,(l>>17)&1,(l>>18)&1,(l>>19)&1,(l>>20)&15};
        if(InterlockedCompareExchange(&stopping,0,0) || !validMs(next.leftMs) ||
           !validMs(next.rightMs) || !validMs(next.releaseMs) || next.radius<1 || next.radius>8)return 0;
        InterlockedExchange(&bypass,1);
        flushReleases();resetPointer();
        if(InterlockedCompareExchange(&stopping,0,0))return 0;
        /* Configuration changes may happen during a physical press. Preserve
           ignored/down state so a matching up is still processed when active.
           On pause or resume, discard old state and always pass unmatched ups. */
        for(int i=0;i<2;i++){
            if(active.off || next.off || (i==1 && active.rightOn!=next.rightOn))buttons[i]=(Button){0};
            else buttons[i].cooldown=0;
            motion[i].dragging=0;
        }
        InterlockedExchange(&bypass,1);
        if(next.off && hook){
            if(!UnhookWindowsHookEx(hook)){requestStop();return 0;}
            hook=0;
        }else if(!next.off && !hook){
            hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
            if(!hook){requestStop();return 0;}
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
            serviceReleases();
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
        }
    }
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
    if(mutex && GetLastError()==ERROR_ALREADY_EXISTS){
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
        CW_USEDEFAULT,CW_USEDEFAULT,484,585,0,0,module,0);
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
    addTrayIcon(window);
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

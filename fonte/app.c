/* Windows x64. The input thread owns the hook, drag timers and filter state. */
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include "filter.h"
enum { TRAY = WM_APP+1, NORMAL=35, PAUSE=101, HOLD=102, RIGHT=103, QUIT=104 };
static HWND window,inputWindow;
static HANDLE inputReady;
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
typedef struct { int pending; DWORD released; } Release;
static Release releases[2];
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
static const UINT upFlags[]={MOUSEEVENTF_LEFTUP,MOUSEEVENTF_RIGHTUP};
static const UINT downFlags[]={MOUSEEVENTF_LEFTDOWN,MOUSEEVENTF_RIGHTDOWN};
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
    if(valid){stabilize=!!s.pointerOn;jitterRadius=s.radius;}
    else{
        n=6*sizeof(DWORD);
        valid=SHGetValueA(HKEY_CURRENT_USER,key,"Painel1",&type,&s,&n)==0 &&
            type==REG_BINARY && n==6*sizeof(DWORD);
    }
    if(valid && validMs(s.leftMs) &&
       validMs(s.rightMs) && validMs(s.releaseMs)){
        gap=s.leftMs; gapRight=s.rightMs; releaseGap=s.releaseMs;
        right=!!s.rightOn; hold=!!s.dragOn; paused=!!s.off;
    }else{
        gap=readOpt("Intervalo",NORMAL); if(!validMs(gap))gap=NORMAL;
        gapRight=releaseGap=gap;
        hold=readOpt("Arraste",0)==1; right=readOpt("Direito",0)==1;
    }
}

static UINT sendEdges(int b,int count){
    INPUT edges[2]={0};
    edges[0].mi.dwFlags=upFlags[b]; edges[1].mi.dwFlags=downFlags[b];
    return SendInput(count,edges,sizeof(INPUT));
}
static void clearPending(int b){
    releases[b].pending=0;
    KillTimer(inputWindow,b+1);
}
static void finishRelease(int b){
    if(releases[b].pending){
        /* If injection is unavailable, let the next physical release through. */
        if(sendEdges(b,1)!=1){
            active.dragOn=0;
            clearPending(b);
            /* The application still holds the delivered down. Let a real up finish it. */
            buttons[b].cooldown=0;
            return;
        }
        buttons[b].down=0;
        buttons[b].cooldown=1;
        buttons[b].lastUp=releases[b].released;
        clearPending(b);
    }
}
static LRESULT CALLBACK mouse(int code,WPARAM message,LPARAM param){
    if(code==HC_ACTION && !active.off){
        MSLLHOOKSTRUCT *m=(MSLLHOOKSTRUCT*)param;
        if(active.pointerOn){
            if(message==WM_MOUSEMOVE){if(suppressMove(m))return 1;}
            else pointer.ready=0;
        }
        if(message==WM_MOUSEMOVE && active.dragOn && !(m->flags&LLMHF_INJECTED)){
            for(int i=0;i<2;i++)
                if(buttons[i].down && !motion[i].dragging && !releases[i].pending &&
                   moved(m->pt,motion[i].origin))motion[i].dragging=1;
        }
        int b=(message==WM_RBUTTONDOWN || message==WM_RBUTTONUP);
        int press=(message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN);
        if(!(m->flags & LLMHF_INJECTED) && (!b || active.rightOn) &&
           (press || message==WM_LBUTTONUP || message==WM_RBUTTONUP)){
            Button *state=&buttons[b];
            UINT clickGap=b?active.rightMs:active.leftMs;
            Release *r=&releases[b];
            if(active.dragOn && press && r->pending){
                /* Windows still sees the original down. Join the new physical press
                   to that drag until its next up. Never inject from the hook. */
                clearPending(b);
                InterlockedIncrement(&repairs);
                return 1;
            }
            if(active.dragOn && !press && state->down && motion[b].dragging){
                if(r->pending)return 1;
                motion[b].lastUp=m->pt;
                r->released=m->time;
                if(SetTimer(inputWindow,b+1,active.releaseMs,0)){r->pending=1;return 1;}
                clearPending(b);
            }
            if(press && state->cooldown && moved(m->pt,motion[b].lastUp))
                state->cooldown=0;
            int ignored=state->ignored;
            if(filter(state,press,m->time,clickGap)){
                if(press && !ignored)InterlockedIncrement(&repairs);
                return 1;
            }
            if(press){motion[b].origin=m->pt;motion[b].dragging=0;}
            else motion[b].lastUp=m->pt;
        }
    }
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
static void reset(void){
    for(int i=0;i<2;i++){
        finishRelease(i);
        buttons[i]=(Button){0};
    }
}
enum { INPUT_CONFIG=WM_APP+8, INPUT_STOP, INPUT_METRICS };
static void stopInput(void){
    if(hook){UnhookWindowsHookEx(hook);hook=0;}
    reset();
}
static LRESULT CALLBACK inputProc(HWND w,UINT msg,WPARAM a,LPARAM l){
    if(msg==INPUT_CONFIG){
        reset();pointer.ready=0;
        Settings next={LOWORD(a),HIWORD(a),LOWORD(l),(l>>16)&1,(l>>17)&1,
                       (l>>18)&1,(l>>19)&1,(l>>20)&15};
        if(validMs(next.leftMs) && validMs(next.rightMs) && validMs(next.releaseMs)
           && next.radius>=1 && next.radius<=8)active=next;
        return 0;
    }
    if(msg==INPUT_METRICS){readDragSize();return 0;}
    if(msg==INPUT_STOP){stopInput();return 0;}
    if(msg==WM_HOTKEY && a==1){
        stopInput();
        TerminateProcess(GetCurrentProcess(),0);
        return 0;
    }
    if(msg==WM_TIMER && a>=1 && a<=2){
        int b=(int)a-1;
        if(releases[b].pending && GetTickCount()-releases[b].released>=active.releaseMs)finishRelease(b);
        return 0;
    }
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
        hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
        emergencyKey=RegisterHotKey(inputWindow,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F11);
    }
    SetEvent(inputReady);
    MSG msg;
    while(hook && GetMessageA(&msg,0,0,0)>0)DispatchMessageA(&msg);
    return 0;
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
    if(msg==WM_CLOSE){DestroyWindow(w);return 0;}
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
        if(inputWindow)SendMessageTimeoutA(inputWindow,INPUT_STOP,0,0,SMTO_ABORTIFHUNG,250,0);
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
    HANDLE thread=(window && inputReady)?CreateThread(0,0,runInput,0,0,0):0;
    if(!thread || WaitForSingleObject(inputReady,5000)!=WAIT_OBJECT_0 || !hook){
        Shell_NotifyIconA(NIM_DELETE,&tray);
        if(!silentLaunch())MessageBoxA(0,"O filtro nao iniciou. Feche e abra novamente.","Clique Firme",MB_ICONERROR);
        ExitProcess(1);
    }
    CloseHandle(thread);
    addTrayIcon(window);
    if(!silentLaunch())showPanel();
    MSG msg;
    while(GetMessageA(&msg,0,0,0)>0){if(!IsWindowVisible(window)||!IsDialogMessageA(window,&msg)){TranslateMessage(&msg);DispatchMessageA(&msg);}}
    ExitProcess(0);
}

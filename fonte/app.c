/* Windows x64. The input thread owns the hook, drag timers and filter state. */
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include "filter.h"
#include "recuperacao.h"
#include "saude.h"
#include "trace.h"
#include "relogio.h"
enum { TRAY = WM_APP+1, NORMAL=80, PAUSE=101, HOLD=102, RIGHT=103, QUIT=104 };
static HWND window,inputWindow;
static HANDLE inputReady, stopEvent, inputThread, watchdogReady, watchdogThread, shutdownComplete;
static volatile LONG bypass=1, heartbeat, watchdogOK, stopping;
static BOOL emergencyKey;
static volatile LONG repairs, received[2], accepted[2], blocked[2], deferred[2];
static volatile LONG downReceived[2], downAccepted[2], downBlocked[2], foreignInjected;
static int rearmRequested;
static DWORD lastHookButtonTick;static int seenHookButton;
static unsigned hookButtonSeen;
#define CF_OWN_RELEASE ((ULONG_PTR)0x434649524d45ULL)
static volatile LONG dragSuspended[2];
static int elevation=-1;
static volatile LONG hookSeen, hookEpochSeen, hookLastTick, rawPackets, hookRestarts, releaseErrors, lateMerges, rawOK, hookSuspect, pointerBlocked, pointerSeen;
static HookHealth health;
static DWORD nextRearm;
typedef struct {DWORD leftMs,rightMs,releaseMs,rightOn,dragOn,off,pointerOn,radius;} Settings;
static Settings active;
static UINT precision=2,activePrecision=2;
static LARGE_INTEGER clockOrigin,clockFrequency;
static DWORD clockBase;
static void initClock(void){
    clockBase=GetTickCount();
    if(!QueryPerformanceFrequency(&clockFrequency) || clockFrequency.QuadPart<=0 ||
       (unsigned long long)clockFrequency.QuadPart>~0ULL/1000000u ||
       !QueryPerformanceCounter(&clockOrigin))clockFrequency.QuadPart=0;
}
static DWORD clockMs(void){
    LARGE_INTEGER now;
    if(clockFrequency.QuadPart>0 && QueryPerformanceCounter(&now) &&
       now.QuadPart>=clockOrigin.QuadPart)
        return counterMillis(clockBase,(unsigned long long)now.QuadPart-(unsigned long long)clockOrigin.QuadPart,
                             (unsigned long long)clockFrequency.QuadPart);
    return GetTickCount();
}
static unsigned long long clockUs(void){
    LARGE_INTEGER now;
    if(clockFrequency.QuadPart>0 && QueryPerformanceCounter(&now) && now.QuadPart>=clockOrigin.QuadPart)
        return (unsigned long long)clockBase*1000u+counterMicros((unsigned long long)now.QuadPart-(unsigned long long)clockOrigin.QuadPart,(unsigned long long)clockFrequency.QuadPart);
    return GetTickCount64()*1000ULL;
}
static HINSTANCE module;
static UINT gapRight=80, releaseGap=35;
static HHOOK hook;
static NOTIFYICONDATAA tray;
static UINT recreated, gap=80, right, hold, paused;
static const char key[]="Software\\CliqueFirme";
static Button buttons[2];
static TraceRing traceRing,traceSnapshot;
enum { TR_PHYSICAL=1, TR_RAW, TR_INJECTED, TR_OWN, TR_CONFIG, TR_REARM, TR_TEST, TR_BYPASS, TR_RELEASE_RESULT, TR_UNFILTERED };
static void traceEvent(unsigned t,unsigned event,unsigned kind,unsigned button,
                       unsigned press,unsigned decision,unsigned flags,unsigned gapMs,
                       unsigned quiet,unsigned age){
    traceAdd(&traceRing,(TraceEntry){t,event,kind,button,press,decision,flags,gapMs,quiet,age});
}
#include "ponteiro.h"
static Calibration calibration;
static volatile LONG calState,calRadius,calRest,calMotion,calRestBlocked,calMotionBlocked;
static DWORD calStarted;
static volatile LONG motionSubms,motionZero,motionTimed;
static unsigned long long lastMotionUs;
static int motionTimedReady;
static void resetMotionTiming(void){
    motionTimedReady=0;InterlockedExchange(&motionSubms,0);
    InterlockedExchange(&motionZero,0);InterlockedExchange(&motionTimed,0);
}
static void noteMotionTiming(unsigned long long us){
    if(motionTimedReady && us>=lastMotionUs){
        InterlockedIncrement(&motionTimed);
        unsigned long long dt=us-lastMotionUs;
        if(!dt)InterlockedIncrement(&motionZero);
        else if(dt<1000)InterlockedIncrement(&motionSubms);
    }
    lastMotionUs=us;motionTimedReady=1;
}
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
    /* The legacy flag remains authoritative for choosing classic after a
       downgrade. The new key distinguishes the two adaptive generations. */
    UINT legacyPrecision=readOpt("PrecisaoAdaptativa",1)!=0;
    precision=legacyPrecision?readOpt("PerfilPonteiro",2):0;
    if(legacyPrecision && (precision==0 || precision>4))precision=2;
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
static int calRunning(void){unsigned c=count(&calState);return c>=1 && c<=4;}
static void calCancel(void){
    if(calRunning()){calPhase(&calibration);resetPointer();InterlockedExchange(&calState,6);}
}
static void calTick(void){
    unsigned phase=count(&calState);
    if(phase<1 || phase>4)return;
    if(!allowed() || active.off){calCancel();return;}
    DWORD elapsed=clockMs()-calStarted;
    unsigned next=elapsed<2000?1:elapsed<10000?2:elapsed<12000?3:elapsed<20000?4:5;
    if(next==phase)return;
    calPhase(&calibration);
    if(next==5){
        unsigned r=calRecommend(&calibration);
        InterlockedExchange(&calRadius,(LONG)r);
        InterlockedExchange(&calRest,(LONG)calibration.seen[0]);
        InterlockedExchange(&calMotion,(LONG)calibration.seen[1]);
        InterlockedExchange(&calRestBlocked,r?(LONG)calibration.blocked[0][r-1]:0);
        InterlockedExchange(&calMotionBlocked,r?(LONG)calibration.blocked[1][r-1]:0);
        resetPointer();
    }
    InterlockedExchange(&calState,(LONG)next);
}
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
    edge.mi.dwExtraInfo=CF_OWN_RELEASE;
    DWORD now=clockMs();
    SetLastError(ERROR_SUCCESS);
    UINT sent=SendInput(1,&edge,sizeof(edge));
    DWORD error=sent==1?0:GetLastError();
    traceEvent(now,0,TR_RELEASE_RESULT,(unsigned)b,0,sent==1?0:1,
        error,releaseRetries[b]+1,now-state->released,flush?1u:0u);
    if(sent==1){
        buttonFinished(state,1);releaseRetries[b]=0;return;
    }
    /* Once delivery fails, do not keep swallowing future physical ups.
       Finish this pending up with bounded retries, but protect subsequent
       clicks by letting their real ups through. Manual Apply re-enables. */
    buttonReleaseFailed(state);
    InterlockedExchange(&dragSuspended[b],1);
    InterlockedIncrement(&releaseErrors);
    if(!flush && releaseRetries[b]++<2){
        state->started=clockMs();state->delay=20;return;
    }
    buttonFinished(state,0);releaseRetries[b]=0;
}
static void serviceReleases(void){
    DWORD now=clockMs();
    for(int i=0;i<2;i++)if(buttonDue(&buttons[i],now))finishRelease(i,0);
}
static void flushReleases(void){for(int i=0;i<2;i++)finishRelease(i,1);}
static DWORD inputWait(void){
    DWORD now=clockMs(), wait=100;
    for(int i=0;i<2;i++)if(buttons[i].pending){
        DWORD elapsed=now-buttons[i].started;
        DWORD left=elapsed>=buttons[i].delay?0:buttons[i].delay-elapsed;
        if(left<wait)wait=left;
    }
    return wait;
}
static LRESULT CALLBACK mouse(int code,WPARAM message,LPARAM param){
    DWORD now=code==HC_ACTION?clockMs():0;
    if(code==HC_ACTION && (!allowed() || active.off) &&
       (message==WM_LBUTTONDOWN || message==WM_LBUTTONUP || message==WM_RBUTTONDOWN || message==WM_RBUTTONUP)){
        const MSLLHOOKSTRUCT *m=(const MSLLHOOKSTRUCT*)param;
        traceEvent(now,m->time,TR_BYPASS,(message==WM_RBUTTONDOWN||message==WM_RBUTTONUP),
            (message==WM_LBUTTONDOWN||message==WM_RBUTTONDOWN),CF_PASS,m->flags,0,0,0);
    }
    if(code==HC_ACTION && allowed() && !active.off){
        const MSLLHOOKSTRUCT *m=(const MSLLHOOKSTRUCT*)param;
        if(m->flags&LLMHF_INJECTED){
            if(message==WM_LBUTTONDOWN || message==WM_LBUTTONUP || message==WM_RBUTTONDOWN || message==WM_RBUTTONUP){
                unsigned own=m->dwExtraInfo==CF_OWN_RELEASE;
                unsigned press=message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN;
                if(!own && press)InterlockedIncrement(&foreignInjected);
                traceEvent(now,m->time,own?TR_OWN:TR_INJECTED,(message==WM_RBUTTONDOWN||message==WM_RBUTTONUP),
                    press,CF_PASS,m->flags,0,0,0);
            }
            resetPointer();motionTimedReady=0;if(calRunning())calPhase(&calibration);goto pass;
        }
        InterlockedIncrement(&hookSeen);InterlockedIncrement(&hookEpochSeen);InterlockedExchange(&hookLastTick,(LONG)now);
        if(message==WM_MOUSEMOVE){
            InterlockedIncrement(&pointerSeen);
            if(active.dragOn)for(int i=0;i<2;i++)
                if(!buttons[i].dragFault && buttons[i].down && !buttons[i].dragging && !buttons[i].pending &&
                   moved(m->pt,origins[i]))buttons[i].dragging=1;
            unsigned long long us=0;
            if(activePrecision>=3 || calRunning()){us=clockUs();noteMotionTiming(us);}
            else motionTimedReady=0;
            if(calRunning()){
                calTick();
                unsigned phase=count(&calState);
                if(phase==2 || phase==4)calObserve(&calibration,phase==2?0:1,(int)m->pt.x,(int)m->pt.y,us,pointerBypass(m));
                goto pass;
            }
            if(active.pointerOn && (activePrecision==4?suppressFusion(m,us):activePrecision==3?suppressAdaptivePro(m,us):activePrecision==2?suppressPro(m,now):activePrecision==1?suppressPrecision(m,now):suppressMove(m)) && allowed()){InterlockedIncrement(&pointerBlocked);return 1;}
            goto pass;
        }
        resetPointer();motionTimedReady=0;if(calRunning())calPhase(&calibration);
        if(message==WM_LBUTTONDOWN || message==WM_LBUTTONUP || message==WM_RBUTTONDOWN || message==WM_RBUTTONUP ||
           message==WM_MBUTTONDOWN || message==WM_MBUTTONUP || message==WM_XBUTTONDOWN || message==WM_XBUTTONUP){
            lastHookButtonTick=now;seenHookButton=1;++hookButtonSeen;
        }
        int b=(message==WM_RBUTTONDOWN || message==WM_RBUTTONUP);
        int press=(message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN);
        if(b && !active.rightOn){
            traceEvent(now,m->time,TR_UNFILTERED,1,press,CF_PASS,m->flags,0,0,0);
            goto pass;
        }
        if((!b || active.rightOn) && (press || message==WM_LBUTTONUP || message==WM_RBUTTONUP)){
            Button *state=&buttons[b];
            InterlockedIncrement(&received[b]);
            if(press)InterlockedIncrement(&downReceived[b]);
            unsigned gapMs=b?active.rightMs:active.leftMs;
            unsigned quiet=state->cooldown?now-state->lastNoise:0,age=state->cooldown?now-state->lastUp:0;
            /* Use the monotonic callback clock for all state transitions:
               event metadata may be stale or non-monotonic. */
            int result=buttonEdge(state,press,now,now,gapMs,active.dragOn,active.releaseMs);
            traceEvent(now,m->time,TR_PHYSICAL,b,press,result,m->flags,gapMs,quiet,age);
            if(result==CF_PASS || result==CF_RECOVER){
                if(press){origins[b]=m->pt;InterlockedIncrement(&downAccepted[b]);}
                InterlockedIncrement(&accepted[b]);
            }else if(allowed()){
                InterlockedIncrement(&blocked[b]);
                if(press)InterlockedIncrement(&downBlocked[b]);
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
    if(active.off || !allowed())return;
    DWORD now=clockMs();
    int suspect=count(&rawOK)?healthCheck(&health,hookButtonSeen,now):0;
    InterlockedExchange(&hookSuspect,suspect);
    if((!suspect && !rearmRequested) || anyHeld() || buttons[0].pending || buttons[1].pending ||
       (!rearmRequested && nextRearm && (LONG)(now-nextRearm)<0))return;
    /* Explicit Apply requests a new hook even if the old non-null handle
       was silently removed. Keep the quiet window for already released buttons. */
    rearmRequested=0;
    InterlockedExchange(&bypass,1);
    int removed=0;
    if(hook && !UnhookWindowsHookEx(hook)){
        if(GetLastError()!=ERROR_INVALID_HOOK_HANDLE){requestStop();return;}
        removed=1;
    }
    hook=0;
    for(int i=0;i<2;i++){
        /* Healthy explicit rearm retains the entire button state.
           A missing/suspect hook can have missed physical transitions. */
        if((suspect || removed) && (buttons[i].down || buttons[i].ignored || buttons[i].recovering)){
            int fault=buttons[i].dragFault;
            buttons[i]=(Button){0};buttons[i].dragFault=fault;startQuiet(&buttons[i],now);
            releaseRetries[i]=0;
        }
    }
    resetPointer();
    hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
    if(!hook){requestStop();return;}
    traceEvent(now,0,TR_REARM,0,0,0,(unsigned)(suspect||removed),active.leftMs,0,0);
    InterlockedIncrement(&hookRestarts);InterlockedExchange(&hookSuspect,0);
    InterlockedExchange(&hookEpochSeen,0);
    healthReset(&health,hookButtonSeen);
    nextRearm=now+5000;
    if(!InterlockedCompareExchange(&stopping,0,0))InterlockedExchange(&bypass,0);
}
enum { TRAY_RETRY = 3 };
static int addTrayIcon(HWND w){
    if(Shell_NotifyIconA(NIM_ADD,&tray) || Shell_NotifyIconA(NIM_MODIFY,&tray)){
        KillTimer(w,TRAY_RETRY);return 1;
    }
    SetTimer(w,TRAY_RETRY,2000,0);return 0;
}
static const char *engineStatus(void){
    if(paused)return "Pausado";
    if(count(&hookSuspect))return "Hook sob suspeita";
    if(!count(&hookEpochSeen))return "Aguardando eventos";
    if(!count(&rawOK))return "Monitor limitado (sem Raw Input)";
    if(clockMs()-count(&hookLastTick)>5000)return "Sem evento recente";
    return "Hook observado";
}
static void tip(void){
    char next[64];wsprintfA(next,"Clique Firme - %s",engineStatus());
    if(!lstrcmpA(tray.szTip,next))return;
    copy(tray.szTip,next);
    Shell_NotifyIconA(NIM_MODIFY,&tray);
}
enum { INPUT_CONFIG=WM_APP+8, INPUT_METRICS, SAFETY_CLOSE, INPUT_RESET, INPUT_TRACE_COPY, INPUT_TRACE_TEST, INPUT_CAL };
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
            DWORD now=clockMs();
            traceEvent(now,0,TR_RAW,0,0,0,data.data.mouse.usButtonFlags,0,0,0);
            /* Raw packets can be delivered in a batch after their hook callbacks.
               Do not treat recently observed button activity as missing input. */
            if(allowed() && (!seenHookButton || now-lastHookButtonTick>=250))
                healthRaw(&health,hookButtonSeen,now);
        }
        return DefWindowProcA(w,msg,a,l);
    }
    if(msg==INPUT_TRACE_COPY){traceSnapshot=traceRing;return 1;}
    if(msg==INPUT_TRACE_TEST){traceEvent(clockMs(),0,TR_TEST,0,0,0,0,active.leftMs,0,0);return 1;}
    if(msg==INPUT_RESET){
        traceClear(&traceRing);
        for(int i=0;i<2;i++){
            InterlockedExchange(&received[i],0);InterlockedExchange(&accepted[i],0);
            InterlockedExchange(&blocked[i],0);InterlockedExchange(&deferred[i],0);
            InterlockedExchange(&downReceived[i],0);InterlockedExchange(&downAccepted[i],0);
            InterlockedExchange(&downBlocked[i],0);
        }
        InterlockedExchange(&repairs,0);InterlockedExchange(&hookRestarts,0);
        InterlockedExchange(&releaseErrors,0);InterlockedExchange(&lateMerges,0);
        InterlockedExchange(&pointerBlocked,0);InterlockedExchange(&pointerSeen,0);resetMotionTiming();InterlockedExchange(&foreignInjected,0);
        /* Do not reset hook heartbeat, health history, or actual button state. */
        return 1;
    }
    if(msg==INPUT_CAL){
        if(calRunning()){calCancel();return 1;}
        if(!allowed() || active.off)return 0;
        calReset(&calibration);resetPointer();calStarted=clockMs();
        InterlockedExchange(&calRadius,0);InterlockedExchange(&calRest,0);InterlockedExchange(&calMotion,0);
        InterlockedExchange(&calRestBlocked,0);InterlockedExchange(&calMotionBlocked,0);
        InterlockedExchange(&calState,1);return 1;
    }
    if(msg==INPUT_CONFIG){
        Settings next={LOWORD(a),HIWORD(a),LOWORD(l),(l>>16)&1,(l>>17)&1,(l>>18)&1,(l>>19)&1,(l>>20)&15};
        if(InterlockedCompareExchange(&stopping,0,0) || !validMs(next.leftMs) ||
           !validMs(next.rightMs) || !validMs(next.releaseMs) || next.radius<1 || next.radius>8 || ((l>>24)&7)>4)return 0;
        calCancel();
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
            /* Applying settings explicitly allows a new drag trial; never
               clear a fault while an old synthetic release is unresolved. */
            if(!buttons[i].pending && !buttons[i].recovering){
                buttons[i].dragFault=0;
                InterlockedExchange(&dragSuspended[i],0);
            }
        }
        InterlockedExchange(&bypass,1);
        if(next.off && hook){
            if(!UnhookWindowsHookEx(hook) && GetLastError()!=ERROR_INVALID_HOOK_HANDLE){requestStop();return 0;}
            hook=0;
        }else if(!next.off && !hook){
            hook=SetWindowsHookExA(WH_MOUSE_LL,mouse,module,0);
            if(!hook){requestStop();return 0;}
        }
        if(active.off!=next.off){
            healthReset(&health,hookButtonSeen);InterlockedExchange(&hookEpochSeen,0);
            InterlockedExchange(&hookSuspect,0);
        }
        rearmRequested=!next.off && !active.off;
        unsigned newProfile=(unsigned)((l>>24)&7);
        if(activePrecision!=newProfile || active.radius!=next.radius || active.pointerOn!=next.pointerOn || active.off!=next.off){
            InterlockedExchange(&pointerSeen,0);InterlockedExchange(&pointerBlocked,0);resetMotionTiming();
        }
        active=next;activePrecision=newProfile;
        traceEvent(clockMs(),0,TR_CONFIG,0,0,0,(active.off?1u:0u)|(active.rightOn?2u:0u)|(active.dragOn?4u:0u)|(active.pointerOn?8u:0u)|(activePrecision?16u:0u)|(activePrecision==2?32u:0u)|(activePrecision==3?64u:0u)|(activePrecision==4?128u:0u),active.leftMs,active.rightMs,active.releaseMs);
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
        healthReset(&health,hookButtonSeen);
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
            serviceReleases();watchHook();calTick();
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
static void hidePanel(HWND w){
    /* Do not leave a live global filter inaccessible if Explorer is down. */
    if(Shell_NotifyIconA(NIM_MODIFY,&tray) || addTrayIcon(w)){ShowWindow(w,SW_HIDE);return;}
    if(IsIconic(w))ShowWindow(w,SW_RESTORE);
    status("Bandeja indisponivel; painel mantido aberto.");
}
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
    if(msg==WM_CLOSE){hidePanel(w);return 0;}
    if(msg==SAFETY_CLOSE){requestStop();DestroyWindow(w);return 0;}
    if(msg==WM_QUERYENDSESSION)return TRUE;
    if(msg==WM_ENDSESSION && a){requestStop();DestroyWindow(w);return 0;}
    if(msg==WM_SIZE && a==SIZE_MINIMIZED){hidePanel(w);return 0;}
    if(msg==WM_COMMAND){
        switch((UINT)a & 65535){
        case 1: case APPLY: applyPanel();return 0;
        case STARTUP: changeStartup();return 0;
        case 2: hidePanel(w);return 0;
        case TEST_CLICK: if(HIWORD(a)==BN_CLICKED){++testClicks;SendMessageA(inputWindow,INPUT_TRACE_TEST,0,0);updateDiagnostics();}return 0;
        case TEST_RESET: if(HIWORD(a)==BN_CLICKED)resetDiagnostics();return 0;
        case CALIBRATE: if(HIWORD(a)==BN_CLICKED)startCalibration();return 0;
        case TRACE_SAVE: if(HIWORD(a)==BN_CLICKED)saveDiagnostic();return 0;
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
    HANDLE token=0;
    TOKEN_ELEVATION info={0};DWORD bytes=0;
    if(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)){
        if(GetTokenInformation(token,TokenElevation,&info,sizeof(info),&bytes))
            elevation=info.TokenIsElevated?1:0;
        CloseHandle(token);
    }
    if(elevation!=1){
        MessageBoxA(0,"O Clique Firme exige autorizacao de administrador.","Clique Firme",MB_ICONERROR);
        ExitProcess(1);return;
    }
    initClock();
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
    activePrecision=precision;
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
    int trayAvailable=addTrayIcon(window);SetTimer(window,DIAG_TIMER,500,0);tip();
    if(!silentLaunch() || !trayAvailable)showPanel();
    MSG msg;
    while(GetMessageA(&msg,0,0,0)>0){
        if(!IsWindowVisible(window)||!IsDialogMessageA(window,&msg)){TranslateMessage(&msg);DispatchMessageA(&msg);}
    }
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

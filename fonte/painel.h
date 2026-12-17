/* Configuration UI and current-user startup registration. */
enum {OPEN_PANEL=WM_APP+2, ACTIVE=201,LEFT_MS,RIGHT_ON,RIGHT_MS,DRAG_ON,DRAG_MS,STARTUP,APPLY,STATUS};
static const WCHAR runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
enum {STABILIZE=212,RADIUS,DIAG,TEST_CLICK,TEST_RESET,DIAG_TIMER=4};
static unsigned testClicks;
static int panelBuilt;
#include "aparencia.h"

static int silentLaunch(void){
    int argc=0, silent=0;
    WCHAR **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv){silent=argc==2 && !lstrcmpiW(argv[1],L"--silencioso");LocalFree(argv);}
    return silent;
}
enum { RUN_CAPACITY=261 };
static DWORD startupCommand(WCHAR command[RUN_CAPACITY]){
    static const WCHAR tail[]=L"\" --silencioso";
    DWORD n=GetModuleFileNameW(0,command+1,RUN_CAPACITY-1);
    if(!n || n+1+ARRAYSIZE(tail)>RUN_CAPACITY)return 0;
    command[0]=L'"';
    for(unsigned i=0;i<ARRAYSIZE(tail);i++)command[n+1+i]=tail[i];
    return (n+1+ARRAYSIZE(tail))*sizeof(WCHAR);
}
static int startupOn(void){
    WCHAR expected[RUN_CAPACITY], stored[RUN_CAPACITY];
    DWORD type=0, bytes=sizeof(stored), expectedBytes=startupCommand(expected);
    if(!expectedBytes || SHGetValueW(HKEY_CURRENT_USER,runKey,L"CliqueFirme",&type,stored,&bytes))
        return 0;
    return type==REG_SZ && bytes==expectedBytes && stored[bytes/sizeof(WCHAR)-1]==0 &&
        !lstrcmpiW(stored,expected);
}
static void check(int id,int on){CheckDlgButton(window,id,on?BST_CHECKED:BST_UNCHECKED);}
static int checked(int id){return IsDlgButtonChecked(window,id)==BST_CHECKED;}
static void status(const char *s){SetDlgItemTextA(window,STATUS,s);}
static void changeStartup(void){
    int result;
    if(checked(STARTUP)){
        WCHAR command[RUN_CAPACITY];
        DWORD bytes=startupCommand(command);
        if(!bytes){check(STARTUP,0);status("Use uma pasta com caminho mais curto.");return;}
        result=SHSetValueW(HKEY_CURRENT_USER,runKey,L"CliqueFirme",REG_SZ,command,bytes);
    }else{
        result=SHDeleteValueW(HKEY_CURRENT_USER,runKey,L"CliqueFirme");
        if(result==ERROR_FILE_NOT_FOUND)result=0;
    }
    check(STARTUP,startupOn());
    status(result?"Falha ao alterar a inicialização.":"Preferência de inicialização salva.");
}
static HWND widget(const char *cls,const char *text,DWORD style,int id,int x,int y,int width,int height){
    HWND child=CreateWindowExA(id==LEFT_MS||id==RIGHT_MS||id==DRAG_MS||id==RADIUS?WS_EX_CLIENTEDGE:0,
        cls,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,window,(HMENU)(INT_PTR)id,module,0);
    if(style&BS_AUTOCHECKBOX && (id==ACTIVE||id==RIGHT_ON||id==DRAG_ON||id==STARTUP||id==STABILIZE))
        SetWindowTheme(child,L"",L"");
    HFONT font=id==TITLE?titleFont:bodyFont;
    SendMessageA(child,WM_SETFONT,(WPARAM)(font?font:GetStockObject(DEFAULT_GUI_FONT)),TRUE);
    return child;
}
static void box(int id,const char *text,int y){
    widget("BUTTON",text,WS_TABSTOP|BS_AUTOCHECKBOX,id,id==STARTUP?20:38,y,394,24);
}
static void interval(int id,const char *label,int y){
    widget("STATIC",label,0,0,54,y+3,282,22);
    HWND edit=widget("EDIT","",WS_TABSTOP|ES_NUMBER|ES_AUTOHSCROLL,id,343,y,56,24);
    SendMessageA(edit,EM_SETLIMITTEXT,4,0);
    widget("STATIC",id==RADIUS?"px":"ms",0,0,406,y+3,30,21);
}
static void refresh(void){
    check(STABILIZE,stabilize);SetDlgItemInt(window,RADIUS,jitterRadius,FALSE);
    check(ACTIVE,!paused);check(RIGHT_ON,right);check(DRAG_ON,hold);check(STARTUP,startupOn());
    SetDlgItemInt(window,LEFT_MS,gap,FALSE);SetDlgItemInt(window,RIGHT_MS,gapRight,FALSE);
    SetDlgItemInt(window,DRAG_MS,releaseGap,FALSE);
}
/* The diagnostic text uses the selected system font. Measure actual wrapped
   height and place the test buttons below it, rather than overlaying line 5. */
enum { DIAG_TOP=520, DIAG_WIDTH=438, DIAG_MIN_HEIGHT=108, DIAG_GAP=10 };
static int lastDiagHeight;
static void layoutDiagnostics(const char *text){
    HWND diag=GetDlgItem(window,DIAG);
    if(!diag)return;
    int height=DIAG_MIN_HEIGHT;
    HDC dc=GetDC(diag);
    if(dc){
        HFONT font=(HFONT)SendMessageA(diag,WM_GETFONT,0,0);
        HGDIOBJ old=font?SelectObject(dc,font):0;
        RECT measure={0,0,DIAG_WIDTH-8,0};
        int measured=DrawTextA(dc,text,-1,&measure,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
        if(measured>0 && measured+12>height)height=measured+12;
        if(old && old!=HGDI_ERROR)SelectObject(dc,old);
        ReleaseDC(diag,dc);
    }
    if(height==lastDiagHeight)return;
    lastDiagHeight=height;
    int buttonY=DIAG_TOP+height+DIAG_GAP;
    MoveWindow(diag,20,DIAG_TOP,DIAG_WIDTH,height,TRUE);
    MoveWindow(GetDlgItem(window,TEST_CLICK),20,buttonY,184,28,TRUE);
    MoveWindow(GetDlgItem(window,TEST_RESET),217,buttonY,130,28,TRUE);
    RECT client,outer;
    if(GetClientRect(window,&client) && GetWindowRect(window,&outer)){
        int desired=buttonY+28+16;
        int current=client.bottom-client.top;
        if(current<desired){
            int newHeight=(outer.bottom-outer.top)+(desired-current);
            int y=outer.top;
            MONITORINFO mi={0};mi.cbSize=sizeof(mi);
            if(GetMonitorInfoA(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mi) &&
               y+newHeight>mi.rcWork.bottom){
                y=mi.rcWork.bottom-newHeight;
                if(y<mi.rcWork.top)y=mi.rcWork.top;
            }
            SetWindowPos(window,0,outer.left,y,outer.right-outer.left,newHeight,
                         SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
}
static void updateDiagnostics(void){
    char buf[512];
    wsprintfA(buf,"%s | Rearmes: %u\r\n"
        "E: %u receb. / %u aceitos / %u bloqueados\r\n"
        "D: %u receb. / %u aceitos / %u bloqueados\r\n"
        "Arraste: %u adiados / %u falhas / %u atrasos\r\n"
        "Ponteiro: %u bloqueios | Cliques teste: %u",
        engineStatus(),count(&hookRestarts),
        count(&received[0]),count(&accepted[0]),count(&blocked[0]),
        count(&received[1]),count(&accepted[1]),count(&blocked[1]),
        count(&deferred[0])+count(&deferred[1]),count(&releaseErrors),count(&lateMerges),count(&pointerBlocked),testClicks);
    layoutDiagnostics(buf);
    SetDlgItemTextA(window,DIAG,buf);
}
static void showPanel(void){
    if(!panelBuilt){
        updateTheme(window);
        bodyFont=CreateFontA(-15,0,0,0,400,0,0,0,1,0,0,5,0,"Segoe UI");
        titleFont=CreateFontA(-25,0,0,0,600,0,0,0,1,0,0,5,0,"Segoe UI");
        widget("STATIC","Configurações do mouse",0,TITLE,20,18,421,36);
        box(ACTIVE,"Ativar filtro do mouse",77);
        interval(LEFT_MS,"Intervalo entre cliques do botão esquerdo",108);
        box(RIGHT_ON,"Filtrar também o botão direito",155);
        interval(RIGHT_MS,"Intervalo entre cliques do botão direito",186);
        box(DRAG_ON,"Proteger arraste contra soltura falsa",233);
        interval(DRAG_MS,"Tempo para confirmar a soltura",264);
        box(STABILIZE,"Estabilizar o ponteiro",304);
        interval(RADIUS,"Raio de tremor (1 a 8 pixels)",335);
        widget("STATIC","Intervalos de 1 a 500 ms. Padrão novo: 80 ms (cliques).",0,HINT,22,376,419,24);
        box(STARTUP,"Iniciar com o Windows direto na bandeja",408);
        widget("BUTTON","Aplicar filtro",WS_TABSTOP|BS_OWNERDRAW,APPLY,20,441,142,36);
        widget("BUTTON","Ir para a bandeja",WS_TABSTOP|BS_OWNERDRAW,2,174,441,156,36);
        widget("STATIC","",0,STATUS,20,489,431,25);
        widget("STATIC","",0,DIAG,20,DIAG_TOP,DIAG_WIDTH,DIAG_MIN_HEIGHT);
        widget("BUTTON","Testar clique aqui",WS_TABSTOP|BS_PUSHBUTTON,TEST_CLICK,20,DIAG_TOP+DIAG_MIN_HEIGHT+DIAG_GAP,184,28);
        widget("BUTTON","Zerar teste",WS_TABSTOP|BS_PUSHBUTTON,TEST_RESET,217,DIAG_TOP+DIAG_MIN_HEIGHT+DIAG_GAP,130,28);
        panelBuilt=1;
    }
    if(!IsWindowVisible(window)){refresh();status(paused?"Filtro desativado.":"Filtro solicitado; veja diagnóstico.");}
    if(!emergencyKey)status("Atalho de saída indisponível.");
    updateDiagnostics();ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);
}
static int commit(Settings s){
    if(InterlockedCompareExchange(&stopping,0,0))return 0;
    DWORD options=s.releaseMs | (s.rightOn<<16) | (s.dragOn<<17) |
                  (s.off<<18) | (s.pointerOn<<19) | (s.radius<<20);
    /* The independent watchdog still handles a genuinely stuck input thread. */
    if(SendMessageA(inputWindow,INPUT_CONFIG,MAKELONG(s.leftMs,s.rightMs),options)!=1)return 0;
    stabilize=s.pointerOn;jitterRadius=s.radius;
    gap=s.leftMs;gapRight=s.rightMs;releaseGap=s.releaseMs;
    paused=s.off;right=s.rightOn;hold=s.dragOn;tip();
    return !SHSetValueA(HKEY_CURRENT_USER,key,"Painel2",REG_BINARY,&s,sizeof(s));
}
static void applyPanel(void){
    Settings s={0}; int ok;
    s.leftMs=GetDlgItemInt(window,LEFT_MS,&ok,FALSE);
    s.rightMs=GetDlgItemInt(window,RIGHT_MS,&ok,FALSE);
    s.releaseMs=GetDlgItemInt(window,DRAG_MS,&ok,FALSE);
    int bad=!validMs(s.leftMs)?LEFT_MS:!validMs(s.rightMs)?RIGHT_MS:!validMs(s.releaseMs)?DRAG_MS:0;
    if(bad){status("Informe um tempo de 1 a 500 ms.");SetFocus(GetDlgItem(window,bad));return;}
    s.radius=GetDlgItemInt(window,RADIUS,&ok,FALSE);
    if(!ok || s.radius<1 || s.radius>8){status("Informe um raio de 1 a 8 pixels.");SetFocus(GetDlgItem(window,RADIUS));return;}
    s.pointerOn=checked(STABILIZE);
    s.off=!checked(ACTIVE);s.rightOn=checked(RIGHT_ON);s.dragOn=checked(DRAG_ON);
    if(!commit(s)){status("Falha ao salvar. Tente aplicar novamente.");return;}
    status(paused?"Filtro desativado. Ajustes salvos.":"Filtro solicitado. Ajustes aplicados.");
}
static void menu(void){
    POINT pt;GetCursorPos(&pt);HMENU h=CreatePopupMenu();if(!h)return;
    char label[64];wsprintfA(label,"Repetições filtradas: %u",(unsigned)InterlockedCompareExchange(&repairs,0,0));
    AppendMenuA(h,MF_GRAYED,0,label); AppendMenuA(h,0,OPEN_PANEL,"Abrir painel");
    AppendMenuA(h,0,PAUSE,paused?"Ativar filtro":"Desativar filtro");AppendMenuA(h,0,QUIT,"Sair");
    SetForegroundWindow(window);
    UINT id=TrackPopupMenu(h,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,window,0);
    DestroyMenu(h);PostMessageA(window,WM_NULL,0,0);
    if(id==OPEN_PANEL)showPanel();
    if(id==QUIT){requestStop();DestroyWindow(window);}
    if(id==PAUSE){
        Settings s={gap,gapRight,releaseGap,right,hold,!paused,stabilize,jitterRadius};
        if(!commit(s))MessageBoxA(window,"Falha ao salvar a alteracao.","Clique Firme",MB_ICONERROR);
        if(panelBuilt){check(ACTIVE,!paused);status(paused?"Filtro desativado.":"Filtro solicitado; veja diagnóstico.");}
    }
}

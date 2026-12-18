/* Configuration UI and current-user startup registration. */
enum {OPEN_PANEL=WM_APP+2, ACTIVE=201,LEFT_MS,RIGHT_ON,RIGHT_MS,DRAG_ON,DRAG_MS,STARTUP,APPLY,STATUS};
static const WCHAR runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
enum {STABILIZE=212,RADIUS,DIAG,TEST_CLICK,TEST_RESET,TRACE_SAVE,PRECISION,CALIBRATE,DIAG_TIMER=4};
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
    WCHAR path[MAX_PATH];DWORD n=GetModuleFileNameW(0,path,MAX_PATH);
    if(!n || n>=MAX_PATH || !PathRemoveFileSpecW(path) || !PathAppendW(path,L"CliqueFirmeLauncher.exe"))return 0;
    DWORD attr=GetFileAttributesW(path);
    if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_DIRECTORY))return 0;
    n=(DWORD)lstrlenW(path);
    if(n+1+ARRAYSIZE(tail)>RUN_CAPACITY)return 0;
    command[0]=L'"';
    for(unsigned i=0;i<n;i++)command[i+1]=path[i];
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
        if(!bytes){check(STARTUP,0);status("Lançador ausente ou caminho muito longo.");return;}
        result=SHSetValueW(HKEY_CURRENT_USER,runKey,L"CliqueFirme",REG_SZ,command,bytes);
    }else{
        result=SHDeleteValueW(HKEY_CURRENT_USER,runKey,L"CliqueFirme");
        if(result==ERROR_FILE_NOT_FOUND)result=0;
    }
    check(STARTUP,startupOn());
    status(result?"Falha ao alterar a inicialização.":"Inicialização salva; UAC será solicitado.");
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
    SendDlgItemMessageA(window,PRECISION,CB_SETCURSEL,precision,0);check(STABILIZE,stabilize);SetDlgItemInt(window,RADIUS,jitterRadius,FALSE);
    check(ACTIVE,!paused);check(RIGHT_ON,right);check(DRAG_ON,hold);check(STARTUP,startupOn());
    SetDlgItemInt(window,LEFT_MS,gap,FALSE);SetDlgItemInt(window,RIGHT_MS,gapRight,FALSE);
    SetDlgItemInt(window,DRAG_MS,releaseGap,FALSE);
}
/* The diagnostic text uses the selected system font. Measure actual wrapped
   height and place the test buttons below it, rather than overlaying line 5. */
enum { DIAG_TOP=494, DIAG_WIDTH=438, DIAG_MIN_HEIGHT=140, DIAG_GAP=10 };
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
    if(height<=lastDiagHeight)return; /* stable buttons; do not shrink while testing */
    lastDiagHeight=height;
    int buttonY=DIAG_TOP+height+DIAG_GAP;
    MoveWindow(diag,20,DIAG_TOP,DIAG_WIDTH,height,TRUE);
    MoveWindow(GetDlgItem(window,TEST_CLICK),20,buttonY,155,28,TRUE);
    MoveWindow(GetDlgItem(window,TEST_RESET),183,buttonY,116,28,TRUE);
    MoveWindow(GetDlgItem(window,TRACE_SAVE),307,buttonY,140,28,TRUE);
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
    static unsigned lastCal=0;
    unsigned phase=count(&calState);
    if(phase!=lastCal){
        lastCal=phase;
        SetDlgItemTextA(window,CALIBRATE,phase>=1&&phase<=4?"Cancelar":"Calibrar");
        if(phase==1)status("Solte o mouse. Medicao inicia em 2 s.");
        if(phase==2)status("Repouso: deixe o mouse totalmente parado.");
        if(phase==3)status("Prepare movimentos finos em 2 s.");
        if(phase==4)status("Mova devagar, incluindo correcoes e curvas.");
        if(phase==5){
            char result[256];unsigned r=count(&calRadius);
            if(r)wsprintfA(result,"Sugestao Fusion: %u px. Aplique se desejar.",r);
            else lstrcpyA(result,"Sem sugestao segura. Ajustes preservados.");
            status(result);
        }
        if(phase==6)status("Calibracao cancelada; ajustes preservados.");
    }
    char buf[768];
    wsprintfA(buf,"%s | Rearmes: %u\r\n"
        "E (pressoes): %u receb. / %u passam / %u bloqueadas\r\n"
        "D (pressoes): %u receb. / %u passam / %u bloqueadas\r\n"
        "Bordas E: %u/%u/%u  D: %u/%u/%u (R/P/B)\r\n"
        "Arraste: %u adiados / %u falhas / %u atrasos\r\n"
        "Mov. %s: %u/%u | Teste: %u | Inj.: %u\r\n"
        "Aplicado: E %u ms / D %u ms (%s)\r\n"
        "Permissao: %s | Arraste: %s",
        engineStatus(),count(&hookRestarts),
        count(&downReceived[0]),count(&downAccepted[0]),count(&downBlocked[0]),
        count(&downReceived[1]),count(&downAccepted[1]),count(&downBlocked[1]),
        count(&received[0]),count(&accepted[0]),count(&blocked[0]),
        count(&received[1]),count(&accepted[1]),count(&blocked[1]),
        count(&deferred[0])+count(&deferred[1]),count(&releaseErrors),count(&lateMerges),
        !stabilize?"off":precision==4?"Fusion":precision==3?"Pro Adaptive":precision==2?"Pro":precision?"adapt.":"classico",count(&pointerBlocked),count(&pointerSeen),testClicks,count(&foreignInjected),gap,gapRight,
        paused?"pausado":right?"E+D":"E",
        elevation<0?"desconhecida":elevation?"administrador":"normal",
        !hold?"desativado":count(&dragSuspended[0])&&count(&dragSuspended[1])?"E+D em modo seguro":
        count(&dragSuspended[0])?"E em modo seguro":count(&dragSuspended[1])?"D em modo seguro":"normal");
    layoutDiagnostics(buf);
    SetDlgItemTextA(window,DIAG,buf);
}
static void startCalibration(void){
    unsigned phase=count(&calState);
    if(phase<1 || phase>4)
        if(MessageBoxA(window,"A calibracao dura 20 s. O estabilizador fica temporariamente em observacao; cliques e arraste continuam. Primeiros 8 s de repouso apos 2 s de preparo, depois 8 s de movimentos finos. Nenhum ajuste sera aplicado automaticamente. Iniciar?","Calibrar mouse",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
    if(SendMessageA(inputWindow,INPUT_CAL,0,0)!=1)status("Ative o filtro antes de calibrar.");
    else updateDiagnostics();
}
static void resetDiagnostics(void){
    if(!panelBuilt)return;
    if(SendMessageA(inputWindow,INPUT_RESET,0,0)!=1){
        status("Falha ao zerar os contadores.");return;
    }
    testClicks=0;updateDiagnostics();status("Contadores zerados.");
}
static int logWrite(HANDLE f,const char *line){
    DWORD len=(DWORD)lstrlenA(line),wrote=0;
    return WriteFile(f,line,len,&wrote,0) && wrote==len;
}
static void saveDiagnostic(void){
    if(SendMessageA(inputWindow,INPUT_TRACE_COPY,0,0)!=1){status("Falha ao copiar o log.");return;}
    WCHAR path[MAX_PATH];
    DWORD len=GetModuleFileNameW(0,path,MAX_PATH);
    if(!len || len>=MAX_PATH || !PathRemoveFileSpecW(path) || !PathAppendW(path,L"DIAGNOSTICO_CLIQUE_FIRME.csv")){
        status("Caminho muito longo para salvar o log.");return;
    }
    HANDLE f=CreateFileW(path,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE){status("Nao foi possivel salvar o log na pasta.");return;}
    char line[1024];int ok;
    wsprintfA(line,"# Clique Firme 2.0.1 experimental; E=%u; D=%u; soltura=%u; direito=%u; arraste=%u; estabilizador=%u; pausado=%u; teste=%u; raw_ok=%u; elevacao=%d; drag_seguro_E=%u; drag_seguro_D=%u; registros=%u; precisao=%u; qpc=%u; perfil=%u; mov_receb=%u; mov_bloq=%u; cal_estado=%u; cal_raio=%u; cal_repouso=%u; cal_mov=%u; cal_bloq_rep=%u; cal_bloq_mov=%u; mov_dt_amostras=%u; mov_dt_subms=%u; mov_dt_zero=%u\r\n",gap,gapRight,releaseGap,right,hold,stabilize,paused,testClicks,count(&rawOK),elevation,count(&dragSuspended[0]),count(&dragSuspended[1]),traceSnapshot.count,!!precision,clockFrequency.QuadPart>0,precision,count(&pointerSeen),count(&pointerBlocked),count(&calState),count(&calRadius),count(&calRest),count(&calMotion),count(&calRestBlocked),count(&calMotionBlocked),count(&motionTimed),count(&motionSubms),count(&motionZero));
    ok=logWrite(f,line)&&logWrite(f,"# kind: 1=physical,2=raw,3=injected,4=own_up,5=config,6=rearm,7=test,8=bypass,9=release_result,10=unfiltered_right; kind9: decision=0 sent/1 failed, flags=GetLastError, gap=attempt, quiet=elapsed_ms, age=flush; decision: 0=pass,1=block,2=repeat,3=defer,4=merge,5=late,6=recover\r\n");
    ok=ok&&logWrite(f,"tick_ms,event_ms,kind,button,down,decision,flags,gap_ms,quiet_ms,age_ms\r\n");
    for(unsigned i=0;ok && i<traceSnapshot.count;i++){
        TraceEntry e=traceGet(&traceSnapshot,i);
        wsprintfA(line,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\r\n",e.t,e.event,e.kind,e.button,e.press,e.decision,e.flags,e.gap,e.quiet,e.age);
        ok=logWrite(f,line);
    }
    CloseHandle(f);
    status(ok?"Log salvo na pasta do Clique Firme.":"Erro ao salvar o log.");
    if(ok)MessageBoxW(window,path,L"Diagnostico salvo",MB_OK);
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
        widget("STATIC","Perfil de precisão",0,0,38,370,154,23);
        HWND profile=widget("COMBOBOX","",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,PRECISION,195,366,205,165);
        SendMessageA(profile,CB_ADDSTRING,0,(LPARAM)"Clássico (HF5)");
        SendMessageA(profile,CB_ADDSTRING,0,(LPARAM)"Adaptativo (1.8)");
        SendMessageA(profile,CB_ADDSTRING,0,(LPARAM)"Precision Pro");
        SendMessageA(profile,CB_ADDSTRING,0,(LPARAM)"Pro Adaptive (experimental)");
        SendMessageA(profile,CB_ADDSTRING,0,(LPARAM)"Precision Fusion");
        SendMessageA(profile,CB_SETCURSEL,precision,0);
        box(STARTUP,"Iniciar com Windows na bandeja (com UAC)",394);
        widget("BUTTON","Aplicar filtro",WS_TABSTOP|BS_OWNERDRAW,APPLY,20,424,142,36);
        widget("BUTTON","Ir para a bandeja",WS_TABSTOP|BS_OWNERDRAW,2,174,424,156,36);
        widget("BUTTON","Calibrar",WS_TABSTOP|BS_PUSHBUTTON,CALIBRATE,342,424,105,36);
        widget("STATIC","",0,STATUS,20,468,431,25);
        widget("STATIC","",0,DIAG,20,DIAG_TOP,DIAG_WIDTH,DIAG_MIN_HEIGHT);
        widget("BUTTON","Testar clique aqui",WS_TABSTOP|BS_PUSHBUTTON,TEST_CLICK,20,DIAG_TOP+DIAG_MIN_HEIGHT+DIAG_GAP,155,28);
        widget("BUTTON","Zerar tudo",WS_TABSTOP|BS_PUSHBUTTON,TEST_RESET,183,DIAG_TOP+DIAG_MIN_HEIGHT+DIAG_GAP,116,28);
        widget("BUTTON","Salvar log",WS_TABSTOP|BS_PUSHBUTTON,TRACE_SAVE,307,DIAG_TOP+DIAG_MIN_HEIGHT+DIAG_GAP,140,28);
        panelBuilt=1;
    }
    if(!IsWindowVisible(window)){refresh();status(paused?"Filtro desativado.":"Filtro solicitado; veja diagnóstico.");}
    if(!emergencyKey)status("Atalho de saída indisponível.");
    updateDiagnostics();ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);
}
static int commit(Settings s,UINT newPrecision){
    if(InterlockedCompareExchange(&stopping,0,0) || newPrecision>4)return 0;
    DWORD options=s.releaseMs | (s.rightOn<<16) | (s.dragOn<<17) |
                  (s.off<<18) | (s.pointerOn<<19) | (s.radius<<20) | (newPrecision<<24);
    /* The independent watchdog still handles a genuinely stuck input thread. */
    if(SendMessageA(inputWindow,INPUT_CONFIG,MAKELONG(s.leftMs,s.rightMs),options)!=1)return 0;
    precision=newPrecision;stabilize=s.pointerOn;jitterRadius=s.radius;
    gap=s.leftMs;gapRight=s.rightMs;releaseGap=s.releaseMs;
    paused=s.off;right=s.rightOn;hold=s.dragOn;tip();
    DWORD savedPrecision=!!precision,savedProfile=precision;
    int oldResult=SHSetValueA(HKEY_CURRENT_USER,key,"Painel2",REG_BINARY,&s,sizeof(s));
    int precisionResult=SHSetValueA(HKEY_CURRENT_USER,key,"PrecisaoAdaptativa",REG_DWORD,&savedPrecision,sizeof(savedPrecision));
    int profileResult=SHSetValueA(HKEY_CURRENT_USER,key,"PerfilPonteiro",REG_DWORD,&savedProfile,sizeof(savedProfile));
    return oldResult||precisionResult||profileResult?2:1;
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
    LRESULT selected=SendDlgItemMessageA(window,PRECISION,CB_GETCURSEL,0,0);
    if(selected<0 || selected>4){status("Selecione o perfil de precisão.");return;}
    int applied=commit(s,(UINT)selected);
    if(!applied){status("Falha ao aplicar. Tente novamente.");return;}
    updateDiagnostics();
    status(applied==2?"Ajustes ativos, mas nao salvos.":paused?"Filtro desativado. Ajustes salvos.":"Ajustes aplicados. Rearme ao soltar os botoes.");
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
        int applied=commit(s,precision);
        if(applied!=1)MessageBoxA(window,applied?"Alteracao aplicada, mas nao salva.":"Falha ao aplicar a alteracao.","Clique Firme",MB_ICONERROR);
        if(panelBuilt){check(ACTIVE,!paused);status(paused?"Filtro desativado.":"Filtro solicitado; veja diagnóstico.");}
    }
}

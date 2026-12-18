/* Ordinary UAC consent for both manual launch and HKCU Run.
   Not a resident component; does not modify permissions or registry. */
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
void start(void){
    WCHAR path[MAX_PATH];DWORD n=GetModuleFileNameW(0,path,MAX_PATH);
    if(!n || n>=MAX_PATH || !PathRemoveFileSpecW(path) || !PathAppendW(path,L"CliqueFirme.exe")){
        MessageBoxW(0,L"Nao foi possivel localizar o Clique Firme.",L"Clique Firme",MB_ICONERROR);ExitProcess(1);
    }
    int argc=0,manual=0;
    WCHAR **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv){manual=argc==2 && !lstrcmpiW(argv[1],L"--manual");LocalFree(argv);}
    SHELLEXECUTEINFOW s={0};
    s.cbSize=sizeof(s);s.fMask=SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
    s.lpVerb=L"runas";s.lpFile=path;s.lpParameters=manual?0:L"--silencioso";s.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&s)){
        DWORD err=GetLastError();
        if(err!=ERROR_CANCELLED)MessageBoxW(0,L"Nao foi possivel iniciar o Clique Firme como administrador.",L"Clique Firme",MB_ICONERROR);
        ExitProcess(1);
    }
    ExitProcess(0);
}

@echo off
setlocal EnableExtensions DisableDelayedExpansion
title Clique Firme 2.0.1 experimental - Compilacao
cd /d "%~dp0" || goto patherror
set "LOG=%CD%\COMPILACAO.log"
>"%LOG%" echo Clique Firme 2.0.1 experimental - %DATE% %TIME%
if errorlevel 1 goto patherror
if not exist "fonte\app.c" goto missingfiles
if not exist "fonte\icone.rc" goto missingfiles
if not exist "fonte\CliqueFirme.ico" goto missingfiles
set "TOOLBIN="
if exist "C:\msys64\ucrt64\bin\gcc.exe" if exist "C:\msys64\ucrt64\bin\windres.exe" set "TOOLBIN=C:\msys64\ucrt64\bin"
if not defined TOOLBIN if exist "C:\msys64\mingw64\bin\gcc.exe" if exist "C:\msys64\mingw64\bin\windres.exe" set "TOOLBIN=C:\msys64\mingw64\bin"
if defined TOOLBIN set "PATH=%TOOLBIN%;%PATH%"
where gcc >>"%LOG%" 2>&1 || goto missingtools
where windres >>"%LOG%" 2>&1 || goto missingtools
set "TARGET="
for /f "delims=" %%T in ('gcc -dumpmachine 2^>nul') do set "TARGET=%%T"
echo Target: %TARGET%>>"%LOG%"
if /i not "%TARGET%"=="x86_64-w64-mingw32" goto wrongtarget
if not exist "build" mkdir "build" >>"%LOG%" 2>&1
if not exist "build" goto failed
echo Compilando recurso...
pushd "fonte" || goto failed
windres -I . icone.rc -O coff -o "..\build\icone.o" >>"%LOG%" 2>&1
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" goto failed
echo Compilando aplicativo...
gcc -std=c11 -Os -Wall -Wextra -Werror -fexec-charset=CP1252 -mwindows -nostartfiles -Wl,-e,start fonte/app.c build/icone.o -s -o build/CliqueFirme.exe -luser32 -lgdi32 -ldwmapi -luxtheme -lshell32 -lshlwapi -lkernel32 -ladvapi32 >>"%LOG%" 2>&1
if errorlevel 1 goto failed
if not exist "build\CliqueFirme.exe" goto failed
pushd "fonte" || goto failed
windres -I . launcher.rc -O coff -o "..\build\launcher.o" >>"%LOG%" 2>&1
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" goto failed
gcc -std=c11 -Os -Wall -Wextra -Werror -mwindows -nostartfiles -Wl,-e,start fonte/launcher.c build/launcher.o -s -o build/CliqueFirmeLauncher.exe -luser32 -lshell32 -lshlwapi -lkernel32 >>"%LOG%" 2>&1
if errorlevel 1 goto failed
if not exist "build\CliqueFirmeLauncher.exe" goto failed
echo Compilacao concluida. Binario experimental em build\CliqueFirme.exe.
echo Nao executar no computador principal; validar em VM conforme LEIA-ME.txt.
echo O script nao inicia o programa automaticamente.
>>"%LOG%" echo Compilacao concluida.
set "RC=0"
goto finish
:missingtools
echo ERRO: GCC ou windres nao encontrado. Instale MinGW-w64 x64 pelo MSYS2.
echo Consulte https://www.msys2.org/ e use o terminal UCRT64.
>>"%LOG%" echo ERRO: ferramentas ausentes.
goto failed
:wrongtarget
echo ERRO: compilador nao corresponde ao Windows x64.
>>"%LOG%" echo ERRO: target incorreto.
goto failed
:missingfiles
echo ERRO: arquivos-fonte ausentes. Extraia todo o ZIP antes de compilar.
>>"%LOG%" echo ERRO: fontes ausentes.
goto failed
:failed
echo.
echo A compilacao falhou. Veja o relatorio abaixo:
type "%LOG%"
set "RC=1"
goto finish
:patherror
echo ERRO: nao foi possivel acessar ou gravar na pasta do projeto.
pause
exit /b 1
:finish
echo.
echo Relatorio: "%LOG%"
pause
exit /b %RC%

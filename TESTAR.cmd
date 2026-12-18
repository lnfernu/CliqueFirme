@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
if exist "C:\msys64\ucrt64\bin\gcc.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"
if exist "C:\msys64\mingw64\bin\gcc.exe" set "PATH=C:\msys64\mingw64\bin;%PATH%"
where gcc >nul 2>&1 || (echo GCC nao encontrado.& pause & exit /b 1)
if not exist build mkdir build
for %%T in (test_filter test_integrado test_pointer test_recuperacao test_rajadas test_trace test_precision test_pro test_adaptive test_fusion) do (
  gcc -std=c11 -O2 -Wall -Wextra -Werror "testes\%%T.c" -o "build\%%T.exe" || exit /b 1
  "build\%%T.exe" || exit /b 1
)
echo Todos os testes portateis passaram.
pause

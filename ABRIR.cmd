@echo off
if not exist "%~dp0build\CliqueFirme.exe" (
 echo Executavel ausente. Extraia o ZIP completo.
 pause
 exit /b 1
)
if not exist "%~dp0build\CliqueFirmeLauncher.exe" (
 echo Lancador ausente. Extraia o ZIP completo.
 pause
 exit /b 1
)
start "" "%~dp0build\CliqueFirmeLauncher.exe" --manual

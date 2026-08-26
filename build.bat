@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"

if not exist "logs" mkdir "logs" >nul 2>nul
for /f "tokens=1-6 delims=/:. " %%a in ("%date% %time%") do set "STAMP=%%c%%a%%b-%%d%%e%%f"
set "STAMP=%STAMP: =0%"

set "PYEXE="
set "PYARGS="
where py.exe >nul 2>nul && set "PYEXE=py.exe" && set "PYARGS=-3"
if not defined PYEXE where python.exe >nul 2>nul && set "PYEXE=python.exe"
if not defined PYEXE goto no_python

%PYEXE% %PYARGS% tools\verify_prepared.py --project "." > last_verify.log 2>&1
set "ERR=%ERRORLEVEL%"
type last_verify.log
copy /y last_verify.log "logs\verify_%STAMP%.log" >nul 2>nul
if not "%ERR%"=="0" goto invalid

set "OUTPUT_STEM="
for /f "tokens=3" %%A in ('findstr /b /c:"TARGET := " standalone_game.mk') do set "OUTPUT_STEM=%%A"
if not defined OUTPUT_STEM goto invalid

del /q "%OUTPUT_STEM%.nds" 2>nul

set "DKP_ROOT="
if defined DEVKITPRO if exist "%DEVKITPRO%\msys2\usr\bin\make.exe" set "DKP_ROOT=%DEVKITPRO%"
if not defined DKP_ROOT if exist "D:\devkitPro\msys2\usr\bin\make.exe" set "DKP_ROOT=D:\devkitPro"
if not defined DKP_ROOT if exist "C:\devkitPro\msys2\usr\bin\make.exe" set "DKP_ROOT=C:\devkitPro"
if not defined DKP_ROOT goto no_devkit

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -DkpRoot "%DKP_ROOT%" -LogPath "%~dp0last_build.log"
set "ERR=%ERRORLEVEL%"
copy /y last_build.log "logs\build_%STAMP%.log" >nul 2>nul

echo.
if not "%ERR%"=="0" goto failed
if not exist "%OUTPUT_STEM%.nds" (
    echo [ERROR] The toolchain reported success, but %OUTPUT_STEM%.nds was not created.
    pause
    exit /b 1
)

%PYEXE% %PYARGS% tools\verify_nds_runtime.py --nds "%OUTPUT_STEM%.nds" > last_runtime_verify.log 2>&1
set "ERR=%ERRORLEVEL%"
type last_runtime_verify.log
copy /y last_runtime_verify.log "logs\runtime_verify_%STAMP%.log" >nul 2>nul
if not "%ERR%"=="0" (
    echo [ERROR] The new ROM is missing required DoJa v136 runtime fixes.
    pause
    exit /b %ERR%
)

echo [OK] ROM created: %OUTPUT_STEM%.nds
echo [LOG] last_build.log
pause
exit /b 0

:failed
echo [ERROR] NDS build failed. Error code: %ERR%
echo [LOG] last_build.log
echo [LOG] Timestamped copy is in the logs folder.
pause
exit /b %ERR%
:no_python
echo [ERROR] Python 3 was not found.
pause
exit /b 1
:no_devkit
echo [ERROR] devkitPro MSYS2 make.exe was not found.
pause
exit /b 1
:invalid
echo [ERROR] DoJa v169 Monster Hunter has not been prepared with a game, or generated data is inconsistent.
echo [LOG] last_verify.log
pause
exit /b 1

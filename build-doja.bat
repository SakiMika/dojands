@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"

if not exist "logs" mkdir "logs" >nul 2>nul
for /f "tokens=1-6 delims=/:. " %%a in ("%date% %time%") do set "STAMP=%%c%%a%%b-%%d%%e%%f"
set "STAMP=%STAMP: =0%"

echo ============================================================
echo   DoJa v169 Monster Hunter - JAR/JAM/SP to Nintendo DS
echo   game.jar: STORED
echo   ScratchPad: original layout + Nintendo LZ77 outer pack
echo   Build logs: last_*.log + logs\timestamped copies
echo ============================================================
echo.
echo Drag a file into this window or paste its full path, then press Enter.
echo.

set "DOJA_JAR="
set "DOJA_JAM="
set "DOJA_SP="
set "DOJA_ROM="
set "DOJA_NAME="
set "DOJA_FONT="
set /p "DOJA_JAR=1. JAR file: "
set /p "DOJA_JAM=2. JAM file: "
set /p "DOJA_SP=3. ScratchPad SP file: "
set /p "DOJA_ROM=4. 4-character save/ROM code [D0JA]: "
set /p "DOJA_NAME=5. Optional ROM name [use JAR name]: "
set /p "DOJA_FONT=6. Optional Japanese TTF/TTC font [auto-detect]: "

set "DOJA_JAR=%DOJA_JAR:"=%"
set "DOJA_JAM=%DOJA_JAM:"=%"
set "DOJA_SP=%DOJA_SP:"=%"
set "DOJA_FONT=%DOJA_FONT:"=%"
if not defined DOJA_ROM set "DOJA_ROM=D0JA"

if not exist "%DOJA_JAR%" goto missing
if not exist "%DOJA_JAM%" goto missing
if not exist "%DOJA_SP%" goto missing
if defined DOJA_FONT if not exist "%DOJA_FONT%" goto missing_font

set "PYEXE="
set "PYARGS="
where py.exe >nul 2>nul && set "PYEXE=py.exe" && set "PYARGS=-3"
if not defined PYEXE where python.exe >nul 2>nul && set "PYEXE=python.exe"
if not defined PYEXE goto no_python

set "OLD_TARGET="
if exist standalone_game.mk for /f "tokens=3" %%A in ('findstr /b /c:"TARGET := " standalone_game.mk') do set "OLD_TARGET=%%A"
if defined OLD_TARGET del /q "%OLD_TARGET%.nds" 2>nul

del /q "unprepared.nds" 2>nul
del /q "embedded\game.jar" 2>nul
del /q "embedded\doja_scratchpad.lz7b" 2>nul
del /q "embedded\osnd_native.pcm" 2>nul
del /q "assets\standalone_icon.bmp" 2>nul
del /q "standalone_game.mk" 2>nul
del /q "include\standalone_game.h" 2>nul
rmdir /s /q "build_doja" 2>nul
rmdir /s /q "build" 2>nul

echo.
echo [1/3] Preparing game...  [log: last_prepare.log]
if defined DOJA_NAME (
    if defined DOJA_FONT (
        %PYEXE% %PYARGS% tools\prepare_doja.py --jar "%DOJA_JAR%" --jam "%DOJA_JAM%" --sp "%DOJA_SP%" --rom-code "%DOJA_ROM%" --name "%DOJA_NAME%" --font "%DOJA_FONT%" > last_prepare.log 2>&1
    ) else (
        %PYEXE% %PYARGS% tools\prepare_doja.py --jar "%DOJA_JAR%" --jam "%DOJA_JAM%" --sp "%DOJA_SP%" --rom-code "%DOJA_ROM%" --name "%DOJA_NAME%" > last_prepare.log 2>&1
    )
) else (
    if defined DOJA_FONT (
        %PYEXE% %PYARGS% tools\prepare_doja.py --jar "%DOJA_JAR%" --jam "%DOJA_JAM%" --sp "%DOJA_SP%" --rom-code "%DOJA_ROM%" --font "%DOJA_FONT%" > last_prepare.log 2>&1
    ) else (
        %PYEXE% %PYARGS% tools\prepare_doja.py --jar "%DOJA_JAR%" --jam "%DOJA_JAM%" --sp "%DOJA_SP%" --rom-code "%DOJA_ROM%" > last_prepare.log 2>&1
    )
)
set "ERR=%ERRORLEVEL%"
type last_prepare.log
copy /y last_prepare.log "logs\prepare_%STAMP%.log" >nul 2>nul
if not "%ERR%"=="0" goto prepare_failed

echo.
echo [2/3] Verifying prepared data...  [log: last_verify.log]
%PYEXE% %PYARGS% tools\verify_prepared.py --project "." > last_verify.log 2>&1
set "ERR=%ERRORLEVEL%"
type last_verify.log
copy /y last_verify.log "logs\verify_%STAMP%.log" >nul 2>nul
if not "%ERR%"=="0" goto verify_failed

echo.
echo [3/3] Building ROM...  [log: last_build.log]
call build.bat
exit /b %ERRORLEVEL%

:missing
echo [ERROR] The selected JAR, JAM, or SP file could not be found.
pause
exit /b 1
:missing_font
echo [ERROR] The selected font file could not be found.
pause
exit /b 1
:no_python
echo [ERROR] Python 3 was not found.
pause
exit /b 1
:prepare_failed
echo [ERROR] Game preparation failed. See last_prepare.log
pause
exit /b %ERR%
:verify_failed
echo [ERROR] Prepared data failed verification. See last_verify.log
pause
exit /b %ERR%

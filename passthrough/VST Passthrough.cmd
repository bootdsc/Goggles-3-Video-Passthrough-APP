@echo off
setlocal
rem ------------------------------------------------------------------------------
rem  G3 camera pass-through launcher (no air unit needed).
rem  Double-click. Goggles 3 on USB with adb working.
rem  Copies app\ to /data/local/tmp/vst on the goggles and runs the scripts there.
rem  On the goggles: double-tap BACK (needs the boot hook's g3btn running).
rem  Details: NOTES.md and app\README.md next to this file.
rem ------------------------------------------------------------------------------
title G3 Pass-through
set "HERE=%~dp0"
set "ADB=adb"
where adb >nul 2>&1 || set "ADB=C:\platform-tools\adb.exe"
set "DEV=/data/local/tmp/vst"
set "ONCE="
rem Optional argument for shortcuts/scripts: start | stop | status
if /i "%~1"=="start"  ( set "ONCE=1" & goto start )
if /i "%~1"=="stop"   ( set "ONCE=1" & goto stop )
if /i "%~1"=="status" ( set "ONCE=1" & goto status )

:menu
if defined ONCE goto :eof
echo.
echo  ===== G3 camera pass-through =====
echo   1  Start pass-through   (copies files, restarts the goggles UI, ~20 s)
echo   2  Stop pass-through    (back to the normal stock UI)
echo   3  Status
echo   0  Exit  (or just Enter)
echo.
set "CH="
set /p "CH=Choose: "
if not defined CH goto :eof
if "%CH%"=="1" goto start
if "%CH%"=="2" goto stop
if "%CH%"=="3" goto status
if "%CH%"=="0" goto :eof
goto menu

:check
"%ADB%" get-state >nul 2>&1
if errorlevel 1 (
  echo  Goggles not found on adb. Restarting adb once...
  "%ADB%" kill-server >nul 2>&1
  "%ADB%" start-server >nul 2>&1
  "%ADB%" get-state >nul 2>&1
  if errorlevel 1 ( echo  Still no goggles. Check the USB cable and that adb works. & exit /b 1 )
)
exit /b 0

:push
"%ADB%" shell -n "mkdir -p %DEV%" || exit /b 1
for %%F in (vst_ui.so vstctl start.sh stop.sh status.sh) do (
  "%ADB%" push "%HERE%app\%%F" "%DEV%/%%F" >nul || ( echo  Copy of %%F failed. & exit /b 1 )
)
"%ADB%" shell -n "chmod 755 %DEV%/vstctl %DEV%/start.sh %DEV%/stop.sh %DEV%/status.sh; chmod 644 %DEV%/vst_ui.so"
exit /b 0

:start
call :check || goto menu
echo  Copying files...
call :push || goto menu
"%ADB%" shell -n "sh %DEV%/start.sh"
echo  Pass-through should appear in both eyes in about 15 seconds.
goto menu

:stop
call :check || goto menu
"%ADB%" shell -n "sh %DEV%/stop.sh"
goto menu

:status
call :check || goto menu
"%ADB%" shell -n "sh %DEV%/status.sh"
goto menu

"%ADB%" shell -n "echo 0 > %DEV%/ctl; sleep 2; killall -9 dji_glasses; %DEV%/vstctl set 0 2 >/dev/null 2>&1; setprop dji.glasses_service 0; sh /data/local/tmp/odji/restart_ui.sh"
goto menu

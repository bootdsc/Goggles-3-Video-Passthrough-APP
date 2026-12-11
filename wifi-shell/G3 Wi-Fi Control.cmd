@echo off
setlocal
rem ------------------------------------------------------------------------------
rem  Goggles 3: Wi-Fi control path (network shell gshd on TCP 5556 + Wi-Fi keeper),
rem  and the USB-C port role (device = adb to the PC, host = plug in a capture card).
rem  1 needs USB adb (after each goggles reboot). 2-5 work over Wi-Fi.
rem  Details: README.md next to this file (gsh.py is the Wi-Fi client).
rem ------------------------------------------------------------------------------
title G3 Wi-Fi Control
set "HERE=%~dp0"
set "ADB=adb"
where adb >nul 2>&1 || set "ADB=C:\platform-tools\adb.exe"
set "DEV=/data/local/tmp/gshd"
set "GSH=python "%HERE%gsh.py""
set "ONCE="
if /i "%~1"=="start"  ( set "ONCE=1" & goto start )
if /i "%~1"=="status" ( set "ONCE=1" & goto status )
if /i "%~1"=="host"   ( set "ONCE=1" & goto host )
if /i "%~1"=="device" ( set "ONCE=1" & goto device )

:menu
if defined ONCE goto :eof
echo.
echo  ===== G3 Wi-Fi control =====
echo   1  Start Wi-Fi control   (over USB adb: copy files, start gshd + Wi-Fi keeper)
echo   2  Status                (over Wi-Fi)
echo   3  USB port to HOST      (over Wi-Fi; adb over USB goes away; auto-reverts in 30 min)
echo   4  USB port to DEVICE    (over Wi-Fi; USB adb comes back)
echo   5  Keep HOST mode alive  (over Wi-Fi; renews the 30-min heartbeat)
echo   0  Exit  (or just Enter)
echo.
set "CH="
set /p "CH=Choose: "
if not defined CH goto :eof
if "%CH%"=="1" goto start
if "%CH%"=="2" goto status
if "%CH%"=="3" goto host
if "%CH%"=="4" goto device
if "%CH%"=="5" goto heartbeat
if "%CH%"=="0" goto :eof
goto menu

:start
"%ADB%" get-state >nul 2>&1 || ( echo  Goggles not on USB adb. & goto menu )
"%ADB%" shell -n "mkdir -p %DEV%"
for %%F in (gshd wifikeep.sh gshctl.sh usbrole.sh) do (
  "%ADB%" push "%HERE%%%F" "%DEV%/%%F" >nul || ( echo  Copy of %%F failed. & goto menu )
)
"%ADB%" shell -n "chmod 755 %DEV%/gshd; sh %DEV%/gshctl.sh start"
for /f "tokens=2 delims=:" %%I in ('"%ADB%" shell -n "ifconfig wlan0 2>/dev/null | grep -o 'inet addr:[0-9.]*'"') do echo %%I>"%HERE%.goggles_ip"
if exist "%HERE%.goggles_ip" ( echo  Goggles Wi-Fi address saved: & type "%HERE%.goggles_ip" ) else ( echo  No Wi-Fi address yet; the keeper brings Wi-Fi up within ~30 s. Run Status then. )
goto menu

:status
%GSH% run "sh %DEV%/gshctl.sh status; sh %DEV%/usbrole.sh status"
goto menu

:host
%GSH% run "sh %DEV%/usbrole.sh host 30"
goto menu

:device
%GSH% run "sh %DEV%/usbrole.sh device"
goto menu

:heartbeat
%GSH% run "touch %DEV%/usb_host_ok; echo heartbeat renewed"
goto menu

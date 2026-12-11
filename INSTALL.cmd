@echo off
setlocal
rem ---------------------------------------------------------------------------
rem  Goggles 3 Video Passthrough APP: one-time install of the boot hook.
rem  Needs: Goggles 3 on USB whose adb shell is already root (id -u = 0). Windows; on Linux/macOS
rem  run the same adb commands by hand (see README.md).
rem ---------------------------------------------------------------------------
set "HERE=%~dp0"
set "ADB=adb"
where adb >nul 2>&1 || set "ADB=C:\platform-tools\adb.exe"
"%ADB%" get-state >nul 2>&1 || ( echo Goggles not found on adb. & goto end )
rem Never run "adb root" / "adb tcpip" on a G3: restarting adbd kills USB adb until a reboot.
for /f %%U in ('"%ADB%" shell -n id -u') do set "UID=%%U"
if not "%UID%"=="0" ( echo adb shell is not root on these goggles; this install needs a root adb shell. & goto end )
"%ADB%" shell -n "mkdir -p /data/local/tmp/vst /data/local/tmp/g3/boot.d; kill $(pidof g3btn) 2>/dev/null; true" || goto end
for %%F in (vst_ui.so vstctl start.sh stop.sh status.sh) do "%ADB%" push "%HERE%passthrough\app\%%F" /data/local/tmp/vst/%%F >nul || goto end
for %%F in (boot.sh g3boot.rc g3btn install.sh rollback.sh) do "%ADB%" push "%HERE%boot\%%F" /data/local/tmp/g3/%%F >nul || goto end
for %%F in (10-defaults.sh 20-g3btn.sh) do "%ADB%" push "%HERE%boot\boot.d\%%F" /data/local/tmp/g3/boot.d/%%F >nul || goto end
"%ADB%" shell -n "chmod 755 /data/local/tmp/vst/vstctl /data/local/tmp/vst/*.sh /data/local/tmp/g3/g3btn /data/local/tmp/g3/*.sh /data/local/tmp/g3/boot.d/*.sh; chmod 644 /data/local/tmp/vst/vst_ui.so; sh /data/local/tmp/g3/install.sh && (setsid sh /data/local/tmp/g3/boot.d/20-g3btn.sh </dev/null >/dev/null 2>&1 &) ; sleep 1; echo button daemon pid: $(pidof g3btn)"
:end
echo.
pause

#!/system/bin/sh
# Restart the stock UI (dji_glasses) with the analog project's loader + display hook
# (same as /data/local/tmp/odji/restart_ui.sh) PLUS /tmp/vst/vst_ui.so, which makes the
# UI turn pass-through on itself. Undo: run /data/local/tmp/odji/restart_ui.sh.
killall -9 dji_glasses 2>/dev/null
sleep 1
setsid sh -c 'exec env ODJI_MODS_DIR=/data/local/tmp/odji/mods LD_PRELOAD=/data/local/tmp/odji/libodji_loader.so:/data/local/tmp/odji/mods/mod_display_hook.so:/tmp/vst/vst_ui.so /system/bin/dji_glasses -g -f' >/data/local/tmp/odji/ui.log 2>&1 </dev/null &
sleep 2
echo "ui pid: $(pidof dji_glasses)"

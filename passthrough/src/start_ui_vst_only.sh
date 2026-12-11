#!/system/bin/sh
# Restart the stock UI (dji_glasses) with ONLY /tmp/vst/vst_ui.so preloaded: no analog
# loader, no display hook, no static overlay. Pass-through turns on ~15 s after start.
# Undo (analog project's own launch): sh /data/local/tmp/odji/restart_ui.sh
killall -9 dji_glasses 2>/dev/null
sleep 1
setsid sh -c 'exec env LD_PRELOAD=/tmp/vst/vst_ui.so /system/bin/dji_glasses -g -f' >/tmp/vst/ui.log 2>&1 </dev/null &
sleep 2
echo "ui pid: $(pidof dji_glasses)"

#!/system/bin/sh
# G3 pass-through: start. Stops the stock UI service and runs the UI with vst_ui.so,
# which turns camera pass-through on ~15 s later. Files live in /data/local/tmp/vst.
D=/data/local/tmp/vst
echo 1 > $D/ctl
echo 1 > $D/prox                      # keep the stock proximity screen-off behaviour
setprop dji.glasses_service 0         # init stops the stock UI and won't respawn it
i=0
while [ "$(getprop init.svc.dji_glasses)" = "running" ] && [ $i -lt 20 ]; do sleep 0.25; i=$((i+1)); done
killall -9 dji_glasses 2>/dev/null
i=0
while [ -n "$(pidof dji_glasses)" ] && [ $i -lt 20 ]; do sleep 0.25; i=$((i+1)); done
setsid sh -c "exec env LD_PRELOAD=$D/vst_ui.so /system/bin/dji_glasses -g -f" >/dev/null 2>&1 </dev/null &
sleep 1
echo "UI started (pid $(pidof dji_glasses)); pass-through comes on in about 15 s."

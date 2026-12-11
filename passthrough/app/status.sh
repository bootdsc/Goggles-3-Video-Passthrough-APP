#!/system/bin/sh
# G3 pass-through: status.
D=/data/local/tmp/vst
P=$(pidof dji_glasses)
echo "UI pid: ${P:-none}   stock UI service: $(getprop init.svc.dji_glasses)"
if [ -n "$P" ] && tr '\0' ' ' < /proc/$P/environ | grep -q vst_ui.so; then echo "UI has vst_ui.so: yes"; else echo "UI has vst_ui.so: no"; fi
echo "media server: $($D/vstctl get 2>/dev/null | grep '^get')"
echo "ctl=$(cat $D/ctl 2>/dev/null)  prox=$(cat $D/prox 2>/dev/null)  lcd_recover=$(getprop dji.debug.lcd_recover)"
a=$(dmesg | grep -c "user get vsync control"); sleep 3; b=$(dmesg | grep -c "user get vsync control")
echo "display reconfigs in 3 s: $((b-a))   (about 3 = the 1 Hz flicker is back; 0 = normal)"
echo "--- last log lines:"
tail -5 $D/vst_ui.log 2>/dev/null

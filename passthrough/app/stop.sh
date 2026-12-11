#!/system/bin/sh
# G3 pass-through: stop. Turns pass-through off and returns to the stock UI service.
D=/data/local/tmp/vst
echo 0 > $D/ctl
sleep 2                               # let the UI turn VST off itself
killall -9 dji_glasses 2>/dev/null
$D/vstctl set 0 2 >/dev/null 2>&1     # make sure the media server has VST off
sleep 1
setprop dji.glasses_service 0
setprop dji.glasses_service 1         # init starts the stock UI
sleep 2
echo "Stock UI running (pid $(pidof dji_glasses)); pass-through off."

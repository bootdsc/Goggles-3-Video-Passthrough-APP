#!/system/bin/sh
# gshctl.sh — start/stop/status of the Goggles 3 Wi-Fi control path.
#   sh gshctl.sh start    start gshd (TCP 5556) and the Wi-Fi keeper if not running
#   sh gshctl.sh stop     stop both (Wi-Fi itself stays as it is)
#   sh gshctl.sh status
# Files: /data/local/tmp/gshd. Never touches adbd. Uses exact names / PID files only.
D=/data/local/tmp/gshd
cd $D || exit 1
keeper_pid() { P=$(cat $D/wifikeep.pid 2>/dev/null); [ -n "$P" ] && [ -d /proc/$P ] && tr '\0' ' ' < /proc/$P/cmdline 2>/dev/null | grep -q wifikeep && echo $P; }
case "$1" in
  start)
    [ -n "$(pidof gshd)" ] || ./gshd 5556
    echo 1 > wifi_keep
    [ -n "$(keeper_pid)" ] || sh $D/wifikeep.sh   # daemonises itself
    sleep 2
    ;;
  stop)
    P=$(keeper_pid); [ -n "$P" ] && { kill $P; i=0; while [ -d /proc/$P ] && [ $i -lt 10 ]; do sleep 0.5; i=$((i+1)); done; }
    [ -n "$(pidof gshd)" ] && kill $(pidof gshd)
    ;;
esac
echo "gshd: $(pidof gshd || echo stopped)  keeper: $(keeper_pid || echo stopped)  keep flag: $(cat wifi_keep 2>/dev/null)"
echo "wlan0: $(ifconfig wlan0 2>/dev/null | grep -o 'inet addr:[0-9.]*' || echo 'no address')  wpa: $(wpa_cli -i wlan0 status 2>/dev/null | grep wpa_state)"
echo "usb port: $(cat /sys/kernel/debug/f9100000.usb/mode 2>/dev/null)  adbd: $(pidof adbd)"

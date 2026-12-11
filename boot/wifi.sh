#!/system/bin/sh
# Wi-Fi control on/off (called by g3btn on tap + hold BACK, or by hand).
#   on : network shell gshd (TCP 5556) + Wi-Fi keeper (joins the saved home network)
#   off: stop both and take Wi-Fi down with DJI's own off sequence (saves battery)
G3=/data/local/tmp/g3
GS=/data/local/tmp/gshd
case "$1" in
  on)
    echo 1 > $G3/wifi_on
    echo 1 > $GS/wifi_keep
    sh $GS/gshctl.sh start
    ;;
  off)
    echo 0 > $G3/wifi_on
    echo 0 > $GS/wifi_keep
    sh $GS/gshctl.sh stop
    busybox kill -9 $(pidof udhcpc) 2>/dev/null
    sh /system/bin/wifi_bt_bss_mgmt.sh 0 2 0 >/dev/null 2>&1
    sh /system/bin/wifi_bt_bss_mgmt.sh 1 1 0 7 >/dev/null 2>&1
    ;;
esac
echo "$(date '+%F %T') wifi $1: $(sh $GS/gshctl.sh status | head -2 | tr '\n' ' ')" >> $G3/boot.log

#!/system/bin/sh
# wifikeep.sh — keep the Goggles 3 on the tester's Wi-Fi outside DJI's wireless streaming mode,
# so the gshd network shell (port 5556) stays reachable.
#
# DJI's wireless service ("wms") loads Wi-Fi when streaming starts and unloads it when it ends
# (from /blackbox/system/system.log, 2026-12-10):
#   ON : sh /system/bin/wifi_bt_bss_mgmt.sh 1 1 0 6 <wlan MAC> 0   (insmod uwe5622 + sprdwl_ng)
#        sh /system/bin/wifi_bt_bss_mgmt.sh 0 3 CN                  (start wpa_supplicant, saved network)
#        busybox udhcpc -i wlan0 -s /system/bin/default.script -b    (address)
#   OFF: kill udhcpc; wifi_bt_bss_mgmt.sh 0 2 0 (stop wpa, wlan0 down); wifi_bt_bss_mgmt.sh 1 1 0 7 (rmmod)
# This keeper replays DJI's own ON sequence when Wi-Fi has been off for two checks in a row
# (never mid-transition), only while /data/local/tmp/gshd/wifi_keep contains 1.
# It never touches adbd. Log: /data/local/tmp/gshd/wifikeep.log (small, capped).
D=/data/local/tmp/gshd
LOG=$D/wifikeep.log
FLAG=$D/wifi_keep
MACF=$D/wlan_mac
# Daemonise: the caller (adb shell, gshctl) returns at once instead of staying as our parent.
if [ "$1" != "--child" ]; then
  setsid sh "$0" --child </dev/null >/dev/null 2>&1 &
  exit 0
fi
echo $$ > /acct/cgroup.procs 2>/dev/null        # out of adbd's cgroup
# one instance only; stop it with: kill $(cat /data/local/tmp/gshd/wifikeep.pid)
# (never pkill/pgrep -f: that also matches the shell running the command)
is_keeper() { [ -d /proc/$1 ] && tr '\0' ' ' < /proc/$1/cmdline 2>/dev/null | grep -q wifikeep; }
OLD=$(cat $D/wifikeep.pid 2>/dev/null)
[ -n "$OLD" ] && [ "$OLD" != "$$" ] && is_keeper $OLD && kill $OLD
echo $$ > $D/wifikeep.pid
trap 'exit 0' TERM INT          # with "sleep & wait" below, a stop takes effect at once
log() {
  [ -f $LOG ] && [ $(wc -c < $LOG) -gt 65536 ] && : > $LOG
  echo "$(date '+%F %T') $*" >> $LOG
}
[ -f $FLAG ] || echo 1 > $FLAG
log "start pid $$, flag $(cat $FLAG)"
off_count=0
while true; do
  if [ -e /sys/class/net/wlan0 ]; then
    off_count=0
    # remember the chip's MAC (DJI passes it to its insmod step) and which saved network
    # we are connected to (DJI's saved list has the home network disabled until selected)
    cat /sys/class/net/wlan0/address > $MACF 2>/dev/null
    ID=$(wpa_cli -i wlan0 status 2>/dev/null | grep "^id=" | cut -d= -f2)
    [ -n "$ID" ] && echo $ID > $D/wifi_netid
    # driver up but no client, no access point and no address: DJI may be switching; leave it
  else
    off_count=$((off_count + 1))
    if [ "$(cat $FLAG 2>/dev/null)" = "1" ] && [ $off_count -ge 2 ] && [ -s $MACF ]; then
      MAC=$(cat $MACF)
      log "wlan0 off for $off_count checks: restoring Wi-Fi with DJI's ON sequence"
      sh /system/bin/wifi_bt_bss_mgmt.sh 1 1 0 6 $MAC 0 >/dev/null 2>&1
      sh /system/bin/wifi_bt_bss_mgmt.sh 0 3 CN >/dev/null 2>&1
      i=0; while [ -z "$(pidof wpa_supplicant)" ] && [ $i -lt 10 ]; do sleep 1; i=$((i+1)); done
      sleep 3
      # DJI keeps the home network saved but disabled; select it (last good id first, then
      # every saved id) until the client reports COMPLETED. Credentials are never read here.
      IDS="$(cat $D/wifi_netid 2>/dev/null) $(wpa_cli -i wlan0 list_networks 2>/dev/null | tail -n +2 | cut -f1)"
      for N in $IDS; do
        wpa_cli -i wlan0 select_network $N >/dev/null 2>&1
        j=0; while [ $j -lt 15 ]; do
          [ "$(wpa_cli -i wlan0 status 2>/dev/null | grep wpa_state)" = "wpa_state=COMPLETED" ] && break 2
          sleep 1; j=$((j+1))
        done
        log "network $N did not connect"
      done
      [ -z "$(pidof udhcpc)" ] && busybox udhcpc -i wlan0 -s /system/bin/default.script -b >/dev/null 2>&1
      sleep 6
      log "after restore: wlan0 $( [ -e /sys/class/net/wlan0 ] && echo up || echo missing ), $(ifconfig wlan0 2>/dev/null | grep -o 'inet addr:[0-9.]*'), wpa $(pidof wpa_supplicant)"
      off_count=0
    fi
  fi
  sleep 5 & wait $!
done

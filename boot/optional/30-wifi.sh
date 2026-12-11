#!/system/bin/sh
# Wi-Fi control on at boot (gshd + keeper), 45 s after the UI starts.
# Crash guard: a marker is set before Wi-Fi comes on and cleared after 120 s of uptime with it on.
# If the marker is still there at boot, the last Wi-Fi start did not survive: skip, so a panic
# can never become a boot loop. Delete /data/local/tmp/g3/wifi_crash_guard to re-arm.
G3=/data/local/tmp/g3
M=$G3/wifi_crash_guard
if [ -f $M ]; then
  echo "$(date '+%F %T') wifi: SKIPPED, last Wi-Fi start did not survive (delete $M to re-arm)" >> $G3/boot.log
  exit 0
fi
sleep 45
echo 1 > $M
sh $G3/wifi.sh on
sleep 120
rm -f $M
echo "$(date '+%F %T') wifi: 120 s up with Wi-Fi on, crash guard cleared" >> $G3/boot.log

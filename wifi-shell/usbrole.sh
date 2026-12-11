#!/system/bin/sh
# usbrole.sh — switch the Goggles 3 USB-C port (DWC3 f9100000.usb) between device (adb to the
# PC) and host (plug in a capture card / receiver), with a dead-man revert.
#
#   sh usbrole.sh host [minutes=10]   port -> host; reverts to device if the heartbeat file
#                                     /data/local/tmp/gshd/usb_host_ok is not touched within
#                                     <minutes> (touch it over the Wi-Fi shell to stay in host)
#   sh usbrole.sh device              port -> device now (USB adb comes back)
#   sh usbrole.sh status
# In host mode USB adb is gone: control the goggles over Wi-Fi (gshd, port 5556). A reboot
# also returns the port to device mode. Never restart adbd ([[g3-never-adb-tcpip]]).
# DJI's Type-C OTG driver (typec-dji-otg) owns the role; the dwc3 debugfs "mode" file is ignored.
# Values = Linux usb_otg_state: 3 = b_peripheral (device, adb to PC), 9 = a_host (host, VBUS out).
OTG=/sys/class/typec_usb_0/typec_usb/otg_state
STR=/sys/class/typec_usb_0/typec_usb/otg_state_str
D=/data/local/tmp/gshd
HB=$D/usb_host_ok
LOG=$D/usbrole.log
log() { echo "$(date '+%F %T') $*" >> $LOG; }
case "$1" in
  host)
    MIN=${2:-10}
    [ -n "$(pidof gshd)" ] || { echo "refusing: gshd (Wi-Fi shell) is not running"; exit 1; }
    ifconfig wlan0 2>/dev/null | grep -q "inet addr" || { echo "refusing: no Wi-Fi address (control would be lost)"; exit 1; }
    touch $HB
    # dead-man: out of adbd's cgroup, own session, survives the port switch
    cat > /tmp/usbrole_deadman.sh <<EOF
#!/system/bin/sh
echo \$\$ > /acct/cgroup.procs 2>/dev/null
while true; do
  sleep 30
  [ "\$(cat $OTG)" = "9" ] || exit 0
  AGE=\$(( \$(date +%s) - \$(stat -c %Y $HB 2>/dev/null || echo 0) ))
  if [ \$AGE -gt \$(( $MIN * 60 )) ]; then
    echo 3 > $OTG
    echo "\$(date '+%F %T') dead-man: heartbeat \${AGE}s old, port back to device" >> $LOG
    exit 0
  fi
done
EOF
    setsid sh /tmp/usbrole_deadman.sh </dev/null >/dev/null 2>&1 &
    log "host requested (dead-man $MIN min), was $(cat $STR)"
    echo 9 > $OTG
    sleep 2
    log "now $(cat $STR) vbus $(cat /sys/class/typec_usb_0/typec_usb/vbus_state)"
    echo "port: $(cat $STR) vbus=$(cat /sys/class/typec_usb_0/typec_usb/vbus_state) (dead-man $MIN min; touch $HB to keep host)"
    ;;
  device)
    echo 3 > $OTG; sleep 2
    log "device requested, now $(cat $STR)"
    echo "port: $(cat $STR)"
    ;;
  *)
    echo "port: $(cat $STR) (otg_state $(cat $OTG)) vbus=$(cat /sys/class/typec_usb_0/typec_usb/vbus_state) attach=$(cat /sys/class/typec_usb_0/typec_usb/attach_state)"
    for d in /sys/bus/usb/devices/*; do
      [ -f $d/idVendor ] && echo "  $(basename $d) $(cat $d/idVendor):$(cat $d/idProduct) $(cat $d/manufacturer 2>/dev/null) $(cat $d/product 2>/dev/null) speed=$(cat $d/speed 2>/dev/null)"
    done
    ;;
esac

#!/system/bin/sh
# Button daemon: double-tap BACK = pass-through, tap + hold BACK 2 s = Wi-Fi control.
[ -n "$(pidof g3btn)" ] || exec /data/local/tmp/g3/g3btn

#!/system/bin/sh
# Boot default: pass-through OFF (double-tap BACK turns it on). Wi-Fi auto-on: optional/30-wifi.sh (not installed by default).
mkdir -p /data/local/tmp/vst
echo 0 > /data/local/tmp/vst/ctl

# wifi-shell: root shell over Wi-Fi (gshd) + Wi-Fi keeper

For working on the goggles with the USB port free. **No authentication: use on a trusted
home network only.** Never use `adb tcpip` on a G3 (it kills USB adb until a restart).

Install (root adb shell):
```
adb shell mkdir -p /data/local/tmp/gshd
adb push gshd gshctl.sh wifikeep.sh usbrole.sh /data/local/tmp/gshd/
adb shell chmod 755 /data/local/tmp/gshd/gshd
adb shell sh /data/local/tmp/gshd/gshctl.sh start     # also: stop | status
```
- `gshd` listens on TCP 5556 and leaves adbd's cgroup, so it survives USB changes.
- `wifikeep.sh` brings Wi-Fi up the way DJI's own manager does and keeps it up (flag file
  `wifi_keep`). It joins networks already saved on the goggles: join a network once through
  DJI's Wi-Fi/streaming menu, and the keeper can use it.
- PC side: `python gsh.py --host <goggles IP> run "uname -a"`, `push`, `pull`
  (or put the IP in `.goggles_ip` next to `gsh.py`).
- At boot: copy `../boot/wifi.sh` to `/data/local/tmp/g3/` and `../boot/optional/30-wifi.sh` to
  `/data/local/tmp/g3/boot.d/`. Read the crash note in the top README first.
- `usbrole.sh`: experiments with the USB-C role knob (`otg_state`), with a dead-man revert.

# AI guide: operating the DJI Goggles 3 with this kit

Read this before touching the goggles. It holds what one unit taught us the hard way.
The details and history are in `passthrough/NOTES.md` and `video-path/NOTES.md` (lab notes;
"the tester" there is the person holding the goggles).

## Device facts (one unit, development build)

- Product `e3t_zv902`, Android 9 userdebug, kernel 5.4.123-rt, ARM64. The adb shell is root.
- **This firmware never sets `sys.boot_completed`.** Hook boot work to
  `on property:dji.glasses_service=1` (the DJI UI starting), as `boot/g3boot.rc` does.
- `/system` is plain ext4, read-only: `mount -o remount,rw /system`, edit, `sync`,
  `mount -o remount,ro /system`. Keep SELinux labels: `chcon u:object_r:system_file:s0 <file>`.
- Stock UI = init service `dji_glasses` (`/system/bin/dji_glasses -g -f`), started and stopped
  by `setprop dji.glasses_service 1/0`. Media = `dji_media_server`; cameras = `dji_camera3`
  (two Hynix HI556 sensors).
- **Charger mode:** a "powered off" G3 on USB still runs Linux (`getprop ro.bootmode` =
  `Charger`) with no UI, no media server and no `gpio_keys`. Check this before debugging
  missing processes.
- Buttons (`getevent -lt`): BACK (next to the joystick) = `KEY_BACK` on `gpio_keys`;
  joystick press = `KEY_ENTER` on `gpio_keys`; joystick directions on `omc_keys`; wheel on
  `wheel_keys`. The power button shows up on **no** input device (handled outside Linux input).
- Panels: two Seeya 1920x1080 OLEDs; in pass-through ("VST 3D timing") both run 1280x720 at 59 Hz.

## How pass-through works

```
dji_glasses  VstManager::setVstState  ->  media_binder_set_liveview_vst_param(state, mode)
  -> dji_media_server: per-eye pipes /system/etc/vst_left_eye_pipe.json / vst_right_eye_pipe.json
     OMX.dji.video_reader.dcam.mdc (1280x720 NV12) -> OMX.dji.iv_renderer.yuv.liveview -> vop0/vop1 plane4
```
- Stock UI only allows it with a paired air unit. `vst_ui.so`, preloaded into `dji_glasses`,
  calls the UI's own exported `vst_set_vst_state(int)` (libapp_util.so). The UI then does
  everything itself: both eyes, full screen.
- Direct path (`vstctl`): binder client type **3** (`Client_Test`); keys
  `liveview_vst_state` (0/1) and `liveview_vst_mode`. Wait ~800 ms after `media_binder_create`
  (earlier calls fail with -1004).
- Control files: `/data/local/tmp/vst/ctl` (1 on, 0 off; the boot default is 0), `prox`
  (proximity screen-off), log `vst_ui.log`.

## Hard rules (each one cost us)

1. **Never restart adbd.** No `adb root` on a non-root adbd, no `adb tcpip`,
   no `setprop ctl.restart adbd`. On this unit USB adb never came back until a full goggles
   restart. For network access, run your own daemon (`wifi-shell/gshd`).
2. **Never set VST mode 1.** It crashed `dji_media_server` twice. Use mode 2.
3. **Never run `/system/bin/npi_tools.sh`**: it deletes factory calibration.
4. **Never print or copy `/data/misc/wifi/wpa_supplicant.conf`**: it holds the user's Wi-Fi passwords.
5. Don't interpose `duss_hal_display_push_frame` to drop UI frames: answering "pushed"
   without pushing froze the goggles several times.
6. Never overwrite a running binary with `adb push` (it killed the running `g3btn`).
   Stop the process first.
7. Per-frame or per-read capture data goes to tmpfs (`/tmp`), never to flash.
8. Don't repack or bypass DJI's signed updater. Don't touch the rpmb, boot0/boot1 or env
   partitions. Show the risk and the rollback before any `/system` change.
9. Clean room: never commit DJI binaries, libraries, firmware or config files. Names and
   behaviour you observe are fine to write down.

## Shell traps (Windows host)

- Git Bash rewrites `/data/...` arguments into Windows paths: `export MSYS_NO_PATHCONV=1`.
- In scripts use `adb shell -n` (otherwise adb eats the script's stdin).
- `adb shell 'cmd &'` dies when the shell closes. Use `setsid sh script.sh </dev/null >/dev/null 2>&1 &`.
- `pkill -f` / `pgrep -f` match their own command line: use `pidof` or pidfiles.
- Run `.cmd` launchers from PowerShell or cmd, not Git Bash.

## Wi-Fi (UNISOC UWE5622)

Bring-up as DJI's own wireless manager does it (see `wifi-shell/wifikeep.sh`):
`sh /system/bin/wifi_bt_bss_mgmt.sh 1 1 0 6 <MAC> 0` (driver), `... 0 3 CN` (wpa_supplicant),
then `wpa_cli` `select_network <id>` (saved networks start disabled), then
`busybox udhcpc -i wlan0 -s /system/bin/default.script -b`. Off: kill udhcpc,
`... 0 2 0`, `... 1 1 0 7`. Saved networks come from DJI's own Wi-Fi/streaming menu:
join a network there once and the keeper can use it.
The chip is not usable as an analog video receiver (see `video-path/NOTES.md`).

## USB-C role

The role follows the cable (CC attach): `/sys/class/typec_usb_0/typec_usb/otg_state`
(3 = device, 9 = host). Writing 9 is ignored while a PC is attached.

## Own video to both eyes (OpenMAX IL from your own process)

- Use OMX struct version 1.0.0.0, and call `duss_hal_initialize()` first with table
  `{"/dev/dji_display", duss_hal_attach_disp, duss_hal_detach_disp},{0}`.
- Renderer `OMX.dji.iv_renderer.yuv.liveview`, vendor indices: ActiveStream 0x01000007
  (eye 0 left, 1 right), OutputSize 0x0700001E, OutputPosition 0x0700000D, Scale 0x07000005,
  InputCrop 0x0700000E.
- While pass-through is off, the media server holds the left eye's plane (vop0 plane4).
- Analog FPV: combine both interlaced fields into a 480-line picture (single 240-line fields
  look unusable), show at 4:3 fit-to-height with side bars, never stretched.

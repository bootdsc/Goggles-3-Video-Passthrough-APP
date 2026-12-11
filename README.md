# Goggles 3 Video Passthrough APP

Camera pass-through on the **DJI Goggles 3** without a paired air unit: the goggles' own
front cameras shown full screen, left camera to the left eye and right camera to the right eye.
**Double-tap BACK** (the button next to the joystick) turns it on and off from any screen.
A small boot hook makes it survive restarts, and gives you one folder where your own
on-goggles apps can start at boot.

Community project, shared so everyone working on the G3 can move faster. All code here is
our own (clean room). No DJI files, firmware or binaries are included; see "Clean room".

> Not affiliated with or endorsed by DJI. "DJI" and "Goggles 3" are DJI trademarks, used
> only to say what hardware this runs on. Use at your own risk; you are modifying your own device.

## What you need

- DJI Goggles 3 (`e3t_zv902`) whose **adb shell is already root** (`adb shell id -u` prints `0`).
  Tested on one unit running a development (userdebug) build: Android 9, kernel 5.4.
  Retail units may not give you root adb; this kit does not try to get it.
- Windows with adb (`platform-tools`). Linux/macOS work too: run the same adb commands by hand.

## Install (once)

1. Goggles on, on USB, `adb devices` lists them.
2. Double-click **`INSTALL.cmd`**. It copies the files to `/data/local/tmp/vst` and
   `/data/local/tmp/g3`, saves the original UI startup file, and adds the boot hook (two small
   changes on `/system`, listed below).
3. Reboot the goggles. **Double-tap BACK** = pass-through on / off.

Undo: `adb shell sh /data/local/tmp/g3/rollback.sh`, then reboot.

The two `/system` changes:
- `/system/etc/init/dji_glasses.rc` gets one line:
  `setenv LD_PRELOAD /data/local/tmp/vst/vst_ui.so`. If that file is ever missing, the linker
  skips it with a warning and the stock UI starts normally.
- `/system/etc/init/g3boot.rc` is added: when the DJI UI starts, run `/data/local/tmp/g3/boot.sh`,
  which runs every script in `/data/local/tmp/g3/boot.d/`.

**Your own apps:** drop a `NN-name.sh` into `/data/local/tmp/g3/boot.d/` and it starts on every
boot. No more `/system` edits needed. Log: `/data/local/tmp/g3/boot.log`.

Try without installing: `passthrough/VST Passthrough.cmd` → Start restarts the UI with the
library loaded and pass-through on; Stop returns to stock. That doesn't survive a reboot,
and the button only works with the boot hook's `g3btn` running.

## What's inside

| Folder | What |
|---|---|
| `passthrough/` | `vst_ui.so` (loaded into the DJI UI; turns pass-through on/off through the UI's own function), `vstctl` (talks to the media server directly), launcher, scripts, sources, full lab notes |
| `boot/` | Boot hook: `g3boot.rc`, `boot.sh`, `boot.d/`, `g3btn` (button daemon), install/rollback, `optional/30-wifi.sh` |
| `wifi-shell/` | `gshd`: a small root shell over TCP 5556, plus a Wi-Fi keeper, for working with the USB port free. **No authentication: trusted home networks only.** |
| `video-path/` | How to draw your own video full screen in both eyes with DJI's renderer from your own process (OpenMAX IL): `omxprobe`, `omxplay`, notes. This is the path for analog/SDR video next. |
| `AI_GUIDE.md` | **Give this to your AI first.** Facts, commands, and the traps that cost us hours. |

## Status

- Pass-through: working, both eyes, full screen (1280x720 at 59 Hz per eye), survives reboots.
- Boot hook and `boot.d`: working.
- `optional/30-wifi.sh` (Wi-Fi + `gshd` at boot): works, but one kernel panic happened about
  8 s after Wi-Fi came on from a button gesture (cause unknown). That gesture was removed, and
  this script has a crash guard. Not installed by default.
- Own video to both eyes (`video-path/`): first light on one eye at 60 fps; work in progress.

## Clean room

- All sources here were written from scratch, using only names and behaviour observed on our
  own device (symbol names, log lines, file paths, binder keys). No DJI code, binaries,
  firmware, config files or documents are included.
- `video-path/include/`: Khronos OpenMAX IL headers, under the Khronos licence (in each file).
- Building `vstctl` / `omxplay` links against libraries **on your own goggles**: pull them into
  a local `pull/` folder (git-ignored). Never commit or share them.

## Build

Android NDK clang, target `aarch64-linux-android28`. Shared library:
```
clang --target=aarch64-linux-android28 -O2 -Wall -fPIC -shared -Wl,--pack-dyn-relocs=none -Wl,-z,max-page-size=4096 vst_ui.c -o vst_ui.so -ldl -llog
```
Executables: same flags with `-fPIE -pie` instead of `-fPIC -shared`.

## Licence

MIT (see `LICENSE`), except `video-path/include/` (Khronos licence).

## Acknowledgements

Designed by Bootdsc, encabulated by Claude.

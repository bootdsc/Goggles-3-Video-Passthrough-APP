# G3 camera pass-through (no air unit) — app

Shows the Goggles 3's own front cameras in both eyes without a paired air unit.

## Use

Double-click `VST Passthrough.cmd` (one folder up), goggles on USB with adb working:

| Choice | What it does |
|---|---|
| 1 Start | Copies this folder to `/data/local/tmp/vst` on the goggles, stops the stock UI service, starts the UI with `vst_ui.so`. Pass-through appears in about 15 s. |
| 2 Stop | Pass-through off, stock UI back (via its init service). |
| 3 Status | UI process, whether `vst_ui.so` is loaded, media server VST state, last log lines. |

Shortcut form: `"VST Passthrough.cmd" start` (also `stop`, `status`).

For everyday use, install the boot hook instead (`INSTALL.cmd` in the repo root).

**On the goggles:** **double-tap BACK** quickly (the button next to the joystick; second press
within 0.45 s of the first) turns pass-through off and on, from any screen including home.
The button is read by `g3btn` (boot hook), which writes `ctl`; `vst_ui.so` applies it.

Button map, read with `getevent -lt` on 2026-12-10:

| Control | Key | Device |
|---|---|---|
| Button next to the joystick | KEY_BACK | gpio_keys |
| Joystick press | KEY_ENTER | gpio_keys |
| Joystick up/down/left/right | KEY_UP / DOWN / LEFT / RIGHT | omc_keys |

The stock pass-through gesture is a tap on the goggles (motion sensor):
`VstManager::handleUserInputByTappingImu` -> `triggerVstToggleRequest` in libapp_util.so.
Tester's decision (2026-12-10): toggle = **double-tap BACK** (first "hold BACK 2 s" with a
UI restart for "on"; replaced at the tester's request). The tap gesture is not used.
Tester-confirmed 09:27: off and on again, both eyes, works.

With the boot hook installed, the UI always starts with the library loaded (pass-through off
until you double-tap). Without it, run Start again after every reboot.

## Files

| File | Where it runs | Purpose |
|---|---|---|
| `vst_ui.so` | inside `dji_glasses` (LD_PRELOAD) | Calls the UI's own `vst_set_vst_state()`; watches `ctl` and `prox`. Source: `../src/vst_ui.c`. |
| `start.sh` / `stop.sh` / `status.sh` | goggles shell | Start / stop / status, as above. |
| `vstctl` | goggles shell | Reads/sets VST straight on the media server (`vstctl get`, `vstctl set 0 2`). Source: `../src/vstctl.c`. |

Control files on the goggles (`/data/local/tmp/vst`): `ctl` (1 on / 0 off),
`prox` (1 = stock proximity screen-off, 0 = off), log `vst_ui.log` (capped 256 KB).

## Known issues (2026-12-10)

- **1 Hz flicker** (two horizontal lines, one frame a second) was seen only in a messy
  state before a clean reboot; gone since (tester, 08:05 and after). If it comes back,
  Status shows "display reconfigs in 3 s" of about 3; reboot the goggles and Start again.
- Turning pass-through off and on again inside one running UI left one eye blank once, in
  the messy state before a clean reboot. In a clean start it works (tester, 09:27).

## Build

See `../NOTES.md` ("Tools") and the repo README. NDK clang, `--target=aarch64-linux-android28`,
`-Wl,--pack-dyn-relocs=none -Wl,-z,max-page-size=4096`.

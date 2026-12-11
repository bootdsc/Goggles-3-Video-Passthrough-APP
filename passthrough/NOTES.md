# Goggles 3 camera pass-through (VST) — working notes

Goal (tester, 2026-12-10): show the Goggles 3's own front cameras on the goggles panel,
left camera to left eye, right camera to right eye, the way stock pass-through does,
**without an air unit paired** (stock only offers it while paired).

Read this file first in a new session. `HANDOFF.md` is the older starting brief; where
the two disagree, this file is newer.

## Status (2026-12-10 08:12) — WORKING, packaged as an app

Pass-through runs on both eyes, **full screen**, with no air unit, no flicker, proximity
normal (tester-confirmed after a clean reboot, 08:26). Use `VST Passthrough.cmd` (project root); details in
`app\README.md`. How: `vst_ui.so` loaded into the UI calls the UI's own
`vst_set_vst_state(1)` (part 4). After a goggles reboot, run Start again.
Next work: see "Roadmap" near the end of this file.

Earlier findings (still true):
- **Pass-through runs with no air unit.** One binder call to `dji_media_server` turns
  it on. The media server has no pairing check. Both VST pipelines start, and both
  eyes' display planes receive camera frames at ~58 fps each.
- The pairing gate is therefore in the **UI** (`dji_glasses`, its menu / IMU-tap
  handler), not in the media server or camera. We skip the UI entirely.
- Open: confirm a visible image with light in front of the goggles. On the first test
  the room was dark: camera AE reported luma 8 vs target 47, LV 0.7, ISO 3200, 1/60 s
  (maxed), so the panel looked black.

## How it works (found by reading stock binaries; clean-room, no DJI code copied)

```
dji_glasses (UI)  VstManager::setVstState(bool)              libapp_util.so
   -> MediaServiceManager::setVstParamWrap
   -> media_binder_set_liveview_vst_param(handle, {state, mode})   libcmediabinder.so
      = media_binder_set_int("liveview_vst_state", s) + ("liveview_vst_mode", m)
   -> binder -> dji_media_server  LiveviewWorkMode::dealWithLiveviewVSTStateChange
      -> LiveviewObjectVST::start()                          libWorkModeLiveview.so
         left pipe  /system/etc/vst_left_eye_pipe.json   -> vop0 plane4
         right pipe /system/etc/vst_right_eye_pipe.json  -> vop1 plane4
         each pipe: OMX.dji.video_reader.dcam.mdc (1280x720 NV12, from dji_camera3)
                    -> OMX.dji.iv_renderer.yuv.liveview
```

- Cameras: two Hynix **HI556** sensors, `liveview_left@hi556` / `liveview_right@hi556`
  in `dji_camera3`, topology `TPLG_HI556_LEFT_STILL_16X9_1080P_LIVEVIEW`.
- Binder client types (`ms_binder_client_type_e`): 1 = `Client_Gui` (the UI, don't use),
  2 = `Client_Arhome` (rejected as invalid on this build), **3 = `Client_Test`** (use this).
- VST mode values: UI labels are "2D" / "3D"; the value on this unit was 2. State: 0 off, 1 on.
- Media server workmode read as 1 (liveview) with no air unit.
- Display planes: plane4 = VST (both vops), plane5 = UI (dji_glasses, ~8 fps with the
  analog stub), plane7 = another media-server layer at 30 fps. VST plane4 covers the UI.

## Tools

### `vstctl/vstctl` (device, ARM64, runs from `/tmp`)
Reads or sets the VST state through the media server's own binder API, as `Client_Test`.
Source: `vstctl/vstctl.c`. Build (Git Bash):
```
N=$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin
$N/clang.exe --target=aarch64-linux-android28 -O2 -fPIE -pie -Wl,--pack-dyn-relocs=none \
  -Wl,--allow-shlib-undefined -Wl,-z,max-page-size=4096 vstctl.c ../pull/lib64/libcmediabinder.so -o vstctl
adb push vstctl /tmp/vstctl && adb shell chmod 755 /tmp/vstctl
```
Use (`/tmp` is tmpfs and cleared on reboot; push again after a reboot):
```
adb shell /tmp/vstctl get          # vst state and mode
adb shell /tmp/vstctl set 1 2      # pass-through ON  (state 1, mode 2)
adb shell /tmp/vstctl set 0 2      # pass-through OFF (back to the normal UI)
adb shell /tmp/vstctl wm           # media server workmode
```
Env: `VST_CLIENT` (default 3), `VST_WAIT_MS` (default 800). The wait is needed: calls
made right after `media_binder_create` fail with -1004 while the client connects.
Return 0 = ok. The "no on_workmode_changed callback" / "task queue thread already
stopped" log lines are harmless (the tool registers no callbacks).

### Stock binaries for reading/linking
Pull them from **your own** goggles (`adb pull /system/bin/...`, `/system/lib64/...`) into a local
`pull/` folder. They are DJI's files: never commit or share them (this repo's .gitignore excludes `pull/`).

## What was tried (and results)

| # | Step | Result |
|---|------|--------|
| 1 | Search UI binaries for "passthrough/realview" | Not found. `AR_HOME` is the AR home-point overlay, not pass-through. |
| 2 | Look for manager classes in `libapp_util.so` | **`VstManager`** = video see-through = pass-through. |
| 3 | vstctl as client 3, no wait | create ok, gets fail -1004 (client still connecting). |
| 4 | Add 800 ms wait | get ok: state 0, mode 2. Client 2 = invalid type (-1003). |
| 5 | `vstctl set 1 2` | Left + right VST pipes start, "VST pipe start success". Panel goes black (VST plane over UI). |
| 6 | Logs with chatty off (`logcat -P "980 1117"`) | Disp[0] and Disp[1] each got ~1700 frames 1280x720 NV12; plane4 ~58 fps per eye. Renderer logs periodic `OMX_ErrorHardware` events and some MDC "Buffer not ready, lost one frame"; display keeps running. |
| 7 | Camera AE log (`/blackbox/camera/log/cam.log`) | luma 8 / target 47, LV 0.7, ISO 3200, 1/60: scene is dark. |
| 8 | eyepiece camera at Exposure -1, Gain 100 | Dim grainy image on the panel; too dim to judge against the eyepiece camera's own noise. Needs light in front of the goggles. |

### Session 1, part 2 (07:30–07:35): what the panel actually shows

| # | Step | Result |
|---|------|--------|
| 9 | Tester picked the goggles up | Panel lit again; the 07:23–07:31 "all black" was at least partly the proximity sensor (`gs_proximity: set away true, ps_data 0`), not only VST. |
| 10 | A/B with eyepiece camera, VST off (`shots/06_vst_off.png`) vs on (`shots/07_vst_on.png`) | Off: analog stub drawn normally. On: the stub's OSD box is stretched and drawn twice, in a band across the panel. So VST on changes how the UI plane (plane5) is laid out. |
| 11 | Tester report with VST on | Only the **left** eye shows anything (the distorted stub); the right eye is black. |
| 12 | Camera service log | Both HI556 sensors run at 59.9 fps; the MDC sender pushes ~120 frames/s (both eyes). AE stays at luma ~8.06 / LV 0.7 / ISO 3200 / 1/60 for 10+ min, even while the goggles were moved. |

Working theory (not yet proven):
- The UI process (dji_glasses + analog stub mods) draws an **opaque** full-screen image on
  plane5, which sits **above** the VST plane4 on the left eye (vop0). Stock UI is presumably
  transparent during VST; the analog stub is not. On the right eye (vop1) the VST plane has
  no stub over it, so it shows the camera, which is near-black.
- The camera picture itself is near-black: luma 8 that does not change when the goggles move
  means the sensors see no light (covered lenses?) or deliver black frames. **Next test:**
  shine a light straight into the front cameras while watching the AE luma line.
  AE luma one-liner:
  `adb shell 'tail -c 300000 /blackbox/camera/log/cam.log | grep -a ae_top_mode_dbg_info | tail -1'`

### Session 1, part 3 (07:36–07:39): cameras confirmed, right eye works

| # | Step | Result |
|---|------|--------|
| 13 | Tester pointed the cameras at a bright light | AE luma 196 / LV 11.6 / ISO 100 / 1/139: **sensors work**. The luma-8 readings were the dim room with the lenses partly covered. |
| 14 | Tester looked in | **Right eye shows the live camera.** Left eye still shows the analog stub's static. |
| 15 | Found the analog overlay's own off switch: `mod_sdr_view.so` checks `/data/local/tmp/odji/sdr-view-off` | `touch` it: UI plane5 drops from ~8 fps to 1 fps (overlay stops drawing). Undo: `rm /data/local/tmp/odji/sdr-view-off`. The canvas file and the UI process are not touched. |

So the left eye's problem is the analog stub layer (dji_glasses + `mod_sdr_view`) drawn
**over** the VST plane on vop0. The mod also knows a flag `/data/local/tmp/odji/analog-on` (not
investigated; analog project's).

### Session 1, part 4 (07:40–07:46): FULL PASS-THROUGH ON BOTH EYES

| # | Step | Result |
|---|------|--------|
| 16 | With the stub overlay off, left eye | Showed the stock UI's idle wallpaper (ocean + boat), interlaced/split across the eye. The UI didn't know VST was on (we went around it), so it kept drawing its normal screen over the camera. |
| 17 | Read the UI's VST code (`libapp_util.so`) | `vst_set_vst_state(int)` (exported C wrapper) -> `VstManager::setVstState` -> binder; on ack `setVstParamAck` -> `pushVstStateToEW` -> the UI's Embedded Wizard layers react. The "air unit" gate is only in the menu. `handleUserInputByTappingImu` -> `triggerVstToggleRequest` (tap-to-toggle path exists). |
| 18 | Built `vst_ui.so`, preloaded into dji_glasses with the analog loader + display hook, via `/tmp/vst/start_ui_vst.sh` | UI log: "set vst state to ON, vst mode to 3D successful". The UI turned its own layers off (BgLayer, OSDLayer, OALayer, MenuLayer, ... "vst state" conditions false). **Tester confirmed: pass-through working on both displays.** |

Notes: mode value 2 = "3D" (the UI saved "3D" to its user-settings database). Stock UI layers
are driven by conditions like `vst state/fpv`, `vst state/menu` (Embedded Wizard `[LayerActive]` traces).

### `vst_ui/vst_ui.so` (device, loaded into dji_glasses)
Source `vst_ui/vst_ui.c`. Only acts inside `/system/bin/dji_glasses`. After `VST_UI_DELAY` s
(default 15, the UI's start-up time) it calls the UI's `vst_set_vst_state()`; then it polls
`/tmp/vst/ctl` every 300 ms: `1` = on, `0` = off. Log `/tmp/vst/vst_ui.log`.
Build (Git Bash, in `vst_ui/`):
```
$N/clang.exe --target=aarch64-linux-android28 -O2 -fPIC -shared -Wl,--pack-dyn-relocs=none \
  -Wl,-z,max-page-size=4096 vst_ui.c -o vst_ui.so -ldl -llog
adb shell mkdir -p /tmp/vst
adb push vst_ui.so /tmp/vst/ ; adb push start_ui_vst.sh /tmp/vst/
```
Use:
```
adb shell 'echo 1 > /tmp/vst/ctl; sh /tmp/vst/start_ui_vst.sh'   # UI restarts, VST on ~15 s later
adb shell 'echo 0 > /tmp/vst/ctl'     # pass-through off (UI back to normal), no restart
adb shell 'echo 1 > /tmp/vst/ctl'     # on again
adb shell sh /data/local/tmp/odji/restart_ui.sh   # back to the analog project's exact UI launch
```
The analog stub overlay is paused by `/data/local/tmp/odji/sdr-view-off`; `rm` it to bring
the static back. All of `/tmp/vst` is lost on reboot.

### Session 1, part 5 (07:46–07:48): 1 Hz white-line flicker, both eyes

Tester: two white lines flicker across the centre of both eyes, about once a second.

| # | Step | Result |
|---|------|--------|
| 19 | Log 1 Hz events | Renderers (node 16 = left, 18 = right) log `OMX_ErrorHardware` once a second. **Not a fault:** it is printed right after each once-a-second "[Disp Profile]" stats report (right eye: 0 repeats, 0 drops). The left display (Graph4) shows bursts of 3–6 repeated frames about once a second. |
| 20 | UI plane5 | Still gets exactly 1 frame/s with VST on (UI layers hidden). The analog display hook (`mod_display_hook.so`) intercepts `duss_hal_display_push_frame`, and `mod_sdr_view.so` paints the canvas into the UI buffer before each push. |
| 21 | Restarted the UI with **only** `vst_ui.so` (`/tmp/vst/start_ui_vst_only.sh`, no analog add-ons) | VST on again at 07:47:58. plane5 still 1 fps, so the stock UI pushes that frame itself. **Tester: still flickering**, both cameras working. Tester also saw the lines behind the stock menus during the ~15 s before VST came on (the VST pipes were still running underneath then). **Analog add-ons ruled out.** |
| 22 | `echo 0 > /tmp/vst/ctl` (07:48:49) | UI turns VST off; media server "VST pipe stop success". Test: do the lines remain with NO camera layer at all? If yes, it's the display/UI; if no, it's the VST camera layer. |

`start_ui_vst_only.sh` = stock UI + `vst_ui.so` only. Undo with the analog project's
`sh /data/local/tmp/odji/restart_ui.sh`.

| 23 | Tester, VST off | **Flicker stopped** with pass-through off, so it is tied to the VST/camera state. |
| 24 | eyepiece camera recording 6 s (`(local recording)`, frames in `(local recording)`) | No 1 Hz line found; the screens were dimming/off. The **proximity sensor** turns the panel off when nobody wears the goggles (`gs_proximity: set away true, ps_data 0`, 4×/s). |
| 25 | Added proximity control to `vst_ui.so`: `/tmp/vst/prox` `0` = auto screen-off disabled (stock `gls_sysmode_set_proximity_enabled`, saved as a user setting "alps_en"), `1` = on again. Restarted the UI (stock + vst_ui only) with prox 0, VST 1. | **Tester: lines gone, everything working.** Likely cause: the proximity "away" handling at 1 Hz while the goggles were not worn. Not proven on video. |

| 26 | Tester: lines came back (07:53) | So proximity was not the cause. |
| 27 | Kernel log | With VST on, once a second: `vop0_dly_work ... lcdc_vop_dly_cfg_handle_core: vop 0: user get vsync control, wait next vsync`. With VST off: none in 6 s. Prime suspect for the 1 Hz lines. |
| 28 | Renderer `OMX_ErrorHardware` | Not a fault: emitted with every 1 s "[Disp Profile]" stats line; no buffer release follows. |
| 29 | After a VST off/on via `/tmp/vst/ctl` | Tester: feed only in **one eye** again. A UI restart (`start_ui_vst_only.sh`) is the known way back to both eyes. Avoid toggling via ctl until this is understood. |
| 30 | Added a UI push filter to `vst_ui.so` (`duss_hal_display_push_frame` interposed; UI pushes held back while VST on, after 3 s grace; `/tmp/vst/uidrop` 0/1) and restarted the UI (07:56:30) | vop0 delayed reconfigs **still 8 in 8 s**, so the UI's 1 fps push is NOT what triggers them. Filter kept (harmless) pending the tester's look. |

| 31 | Tester's own recording `(local recording)` (frames `(local recording)`) | **The lines, seen:** two horizontal lines across the *camera picture only* (not UI/bezel), at about 1/3 and 2/3 of its height, for **one camera frame**, every 30 frames (1.0 s). Frame image: `shots/16_flash_frame.png`. |
| 32 | Logs at the same time | Renderers repeat a frame about once a second (right: exactly 1/s, left 1–6/s); MDC source "Buffer not ready, lost one frame ... empty queue size 0". Theory: on a repeat the display re-reads a buffer the camera is already overwriting -> torn frame with seams = the lines. **Not proven.** |
| 33 | Tried to give the pipes more buffers (`bufferCount` 8 -> 16) by bind-mounting edited copies of `/system/etc/vst_*_eye_pipe.json` from /tmp | `mount --bind` of a file: **EINVAL**, nothing changed. The right-eye json has no `bufferCount` line at all (differs from left). |
| 34 | **Goggles froze / crashed several times** (tester), adb went "offline" ~07:58 | Most likely cause: the UI push filter (step 30) answering "pushed" without pushing, so the UI waits for buffers that never return. **Filter now off by default in the source** (`g_drop_enabled = 0`, `uidrop` 1 ignored). Do not re-enable. |

| 35 | Tester observation when the video stopped (~07:58) | The picture went black **in chunks**, and the two line positions were the **last part of the frame to go**. So the panel is updated in horizontal bands, and the lines are the band seams. This points to a display-timing glitch at band boundaries (fits the 1 Hz vop0 delayed reconfig, step 27), not a torn camera buffer (step 32). Next: find which caller triggers the 1 Hz `lcdc_vop_dly_cfg` and stop only that, reading logs before changing anything live. |

### Session 1, part 6 (08:00–08:05): packaged as an app

- Goggles rebooted by the tester at ~08:01 (after the freezes). After a reboot the stock UI
  runs as init service `dji_glasses` (`/system/etc/init/dji_glasses.rc`, controlled by
  property `dji.glasses_service` 1/0; not oneshot, so killing it makes init respawn it).
- **App:** `VST Passthrough.cmd` (project root) + `app\` (see `app\README.md`). Files go to
  `/data/local/tmp/vst` (persistent). Start = `setprop dji.glasses_service 0`, then the UI
  with `LD_PRELOAD=/data/local/tmp/vst/vst_ui.so`. Stop = VST off via the UI, kill, `vstctl
  set 0 2`, `dji.glasses_service` 0 -> 1. Button: hold BACK 2 s (gpio_keys, found by name); replaced by double-tap BACK in part 9.
- `vst_ui.c` rewritten: push filter **removed entirely**, files in `/data/local/tmp/vst`,
  log capped at 256 KB, `prox` set to 1 by start.sh (stock proximity behaviour restored).
- Launcher Start ran at 08:03:18; VST on at 08:03:33 (status: UI has vst_ui.so, media
  server state 1). Tester check of both eyes and the BACK button: pending.
- Testing the launcher: pipe input into `set /p` is unreliable and `adb shell` eats stdin;
  use the argument form `cmd /c "\"...\VST Passthrough.cmd\" status"` from PowerShell.

### Session 1, part 7 (08:05–08:12): clean boot result, boot-mode research

- **Tester after the reboot + launcher Start: both eyes working, no flicker, proximity
  screen-off working normally.** Display reconfigs (`user get vsync control`): 0 per 6 s.
  The 1 Hz lines came from state in the earlier session (analog UI/camera handling, many UI
  restarts, VST off/on toggles), not from pass-through itself. `status.sh` now prints the
  live reconfig count (about 3 per 3 s = flicker back).
- `dji.debug.lcd_recover` toggles enable/disable with the proximity sensor (UI sets it).
  It was "enable" during the flicker but is also "enable" now with no flicker: not the cause.
- **Aircraft selection (stock):** ProductManager saves the new drone type into the UI's user
  settings database and sends it as a V1 command to another module, then the goggles reboot.
  `start_dji_system.sh` / `product_config.sh` do **not** branch on drone type: the same
  Android services start every boot (`dji.*_service` props), only `bootmode == 1` (charger)
  differs. So the "different thing" after a switch is the radio/link side and UI presets.
- **No stock boot hook from /data** for our code: `product_aging_config` only runs
  `/system/bin/aging_test.sh` when `/data/dji/amt/state` says aging (factory test; also
  disables shutdown/suspend: don't use). `start_upgrade_test.sh -r` only feeds
  `/data/upgrade_test_param` to DJI's upgrade_test (updater-adjacent: don't use).
- The analog project (the analog SDR project (separate, not in this repo)) is volatile by design ("no writes to /system")
  and already injects an **ODJI row into the stock sidebar menu** via its UI loader.

### Session 1, part 8 (08:12–08:20): committed; the border

- Committed: launcher, app/, sources, notes. `pull/` and
  `shots/` are git-ignored; `.gitattributes` keeps `*.sh` LF (Android sh) and `*.cmd` CRLF.
- `vstctl` gained `geti KEY...` / `seti KEY VAL` (any media-server int key).
  `liveview_display_width/height/position_x/y`: get fails -1013 (not supported here).
  `liveview_scale_percent` = 100 (belongs to the drone-feed object `LiveviewObjectPigeon`).
- **Why the border:** panel = Seeya `seeya_049wdm0x`, 1920×1080 per eye. VST frames are
  1280×720 and the renderer (`libOmxLiveDispSink`, `dji::DisplaySink`) outputs 1280×720:
  log `videoDef res: 1280*720, ouput resolution:1280*720`. `getOutputSizeFromTiming()` keeps
  an output size if one is already set (object fields +0x274 / +0x278); otherwise it maps
  the vop timing id to a size, and the VST "3D timing" (`Switch to 3D timing success`) maps
  to 1280×720. The fields are otherwise only written by `DisplaySink::setConfig()`, which
  the VST code never calls. The renderer can scale planes (`duss_hal_display_plane_scale_set`,
  log "Current plane support scale operation").
- **Do not set VST mode 1:** `vstctl set 1 1` (mode 2 -> 1) **crashed dji_media_server twice**
  (tombstones 08:16; init restarted it with VST off). Restored with launcher Stop + Start.
- `start.sh` now waits for the old UI process to exit (once printed two UI pids).
- **After the two media-server crashes** (launcher Stop+Start, 08:17): tester saw the
  **right eye full screen** (what we want) and the **left eye blank**. Both renderers were
  running (~60 fps each). Kernel: every VST start (also the clean one after reboot) sets
  **both** vops to timing `res: 1901` = 1280×720 @ 59 Hz (vop0 = left, MIPI 4 lanes;
  vop1 = right, 2 lanes; native panel timing is `res: 2011` / UI `res: 0` = 1920×1080), and
  vop0 logs `plane 5/6 pushframe size mismatch current timing` (UI layers are 1920×1080).
  The timing logs were identical in the broken and the clean state, so the full-screen /
  blank split came from state the logs don't show (likely the panels after the crash).
  Lead: in 720p timing a panel *can* show the picture full screen (right eye did).
- Recovery: `adb reboot`, then launcher Start (08:25): one UI pid, VST on, 0 reconfigs.
- **Tester, 08:26: both eyes FULL SCREEN.** So the 720p VST timing fills both panels when the
  start is clean. Most likely cause of the earlier border / blank eye: `start.sh` launched our
  UI while the old stock UI was still exiting (08:15 printed two UI pids; the 08:03 start
  that gave the border had the same race). Fixed at 08:17 by waiting for the old UI to exit.
  One clean start so far: watch the next starts. The "panel state" theory above was a guess
  from logs and is not needed.
- Full-screen options (not done, tester to choose): (a) preload a small library into
  `dji_media_server` (an init service, restartable like the UI) that sets the renderer's
  output size to 1920×1080 or scales plane 4 via `duss_hal_display_plane_scale_set`;
  (b) camera/pipe at 1920×1080 (pipe json is read-only in /system; file bind-mount gave EINVAL).

### Session 1, part 9 (09:20–09:28): double-tap BACK

- Tester: holding BACK did nothing. Cause: after launcher Stop the plain stock UI runs, so
  `vst_ui.so` (the button watcher) was not loaded at all. Also the old "on" path restarted
  the UI (15 s).
- Button map (getevent): button next to the joystick = KEY_BACK (gpio_keys); joystick
  press = KEY_ENTER (gpio_keys); joystick directions = KEY_UP/DOWN/LEFT/RIGHT (omc_keys).
- `vst_ui.so` now: **double-tap BACK** (2 presses <= 450 ms) toggles pass-through directly
  through the UI (`ctl` 0/1), from any screen. Start leaves the library loaded.
- **Tester-confirmed 09:27: off and on again, both eyes, "works perfectly"** (log: 226 ms
  and 232 ms taps). The earlier one-eye failure on off->on was the messy pre-reboot state.

### Observation (tester, 09:30): right camera noisier

The right eye's camera looks grainier (more ISO-like noise) than the left, brightness
identical. Leads from the camera log, not tested: AE is computed once and applied to both
sensors (same exposure/gain); the right sensor logs the LEFT topology
(`liveview_right@hi556 ... topo:TPLG_HI556_LEFT_STILL_16X9_1080P_LIVEVIEW`), so per-sensor
tuning/denoise may be the left one's; both log `sbpc not calibrated` (no static bad-pixel
correction); or simple sensor-to-sensor variation (dev unit, calibration possibly missing).
Tester also sees **3+ dead/stuck pixels in the LEFT camera**. That matches the missing
static bad-pixel correction: with no sbpc map, defective pixels are not filled in from
their neighbours. A per-sensor sbpc/calibration file the camera service fails to find is
the first thing to look for, if this is ever worth fixing.
Tester: a calibration-type error showed on screen at the very first power-up (no longer
shown). Another on-screen error still appears at times and clears by itself much later.
Not identified yet; the UI logs notifications as `gs_notification_ui_propose_item code N`,
so match the time it appears against logcat.
**Identified (09:36): the on-screen "Goggles sensor system error [HMS0x…" is HMS
`0x1B200003`** (alarm 0x1B200003, source 0x1B20, error 0x0003, level 4), sent once a
second "From HOST:0x1902" = the goggles' microcontroller (it also reports battery level),
handled by `dji_sys` (`hms_ctx_thread`). Present in `/blackbox/system` logs since at least
07:58. Listed in `/system/etc/hms_errorcode_list.txt`, no text in the firmware (UI strings
are compressed). Web search: no description of this code; forum reports pair "Sensor
System Error" with "IMU Initialization Error" after updates. No effect seen on
pass-through, displays or buttons. Sender 0x1902 = the E3T's **M7 co-processor**
(`get_battery_info_from_e3tm7`), which runs battery, IMU, proximity and buttons. Tester's
history: batteries drained to brown-out on display, replaced, then many calibration
errors; one full charge/discharge cleared all but this one. Battery now healthy (8.03–8.05 V,
92 %, 25.0 °C, no warning flags; `bat_charge` toggles 0/1 on USB, likely the port's
current limit). Likely a sensor calibration lost in the brown-outs, not the battery.
Tester: may simply be permanent on this developer firmware; treat as cosmetic.
The dev menu has many calibration options: only the plain IMU/gyro one is a safe try; factory
calibrations (camera, display, compass) can overwrite stored data and need test rigs.
Options: try a goggles IMU calibration if the stock menu
has one (`fcSensorStartImuCali` exists); read the microcontroller's status replies; ask DJI.

## Roadmap (tester, 2026-12-10) — later, as separate pieces

1. **Mode switch like the aircraft selection:** pick a mode in the goggles' own menu:
   Stock DJI / Pass-through / Analog / PC display. Best fit: a menu row in the stock sidebar
   (as the analog project does) instead of a reboot. "Reboot into a mode" needs code to run
   at boot; the stock system has no /data hook, so that means either one PC click after boot
   (today) or a one-line change to `/system/etc/init/dji_glasses.rc` (system partition
   write; tester's decision, show risk/rollback first).
2. **Lean modes:** in a mode, stop services it does not need (`dji.*_service` props:
   wlm, lte, gfsk, sdrs agent, flight-related...) for heat/battery. Measure what VST needs first.
3. **Pass-through as a button inside Analog mode**, and **picture-in-picture** (stock G3 has
   a "Real View PiP"; the VST object has modes; investigate).
4. **PC display mode:** video from the PC to the goggles (extra monitor, movies). Stock media
   server already has network/RTP playback and DLNA pieces (`rtp_player_pipe_aac.json`,
   `libplatinum`, `OMXFFNetDemuxer`, `wifi_share_pipe.json`): check before building new.
5. **Stereo 3D from the PC:** separate left/right images (the VST pipes already drive the
   eyes independently), for 3D video/games. Tester: these goggles don't cause eye fatigue.

eyepiece camera: the tester has to hand-hold the webcam and refocus the goggle optics (~5 min), so
do not plan on eyepiece camera for quick checks. Use device logs; ask the tester for one look at the end.

Remember: proximity auto-off is now **disabled** in the user settings. Turn it back on with
`adb shell 'echo 1 > /tmp/vst/prox'` while vst_ui.so is loaded, or in the goggles' menu.

## Not yet done / next

1. Light in front of the goggles, then eyepiece camera recording -> frames, judge both eyes and stability.
2. Understand the periodic `OMX_ErrorHardware` from the renderers (does it drop frames? visible?).
3. A way to switch it on without adb: e.g. a button or tap handled by our own code, or
   bypassing the UI's pairing check. Tester to choose.
4. Coordinate with the analog project: VST plane4 sits over the UI plane where the analog
   stub draws. Turn VST off (`set 0 2`) to give the panel back.

## Rules carried over
No firmware publishing or signed-updater bypass; never touch rpmb/boot0/boot1/env;
no zero-recovery steps; capture data only in tmpfs; clean room (no DJI/Visor code
copied; OpenDJI/AnalG3N MIT reusable with credit); Goggles 3 only; write "DJI".
Don't write `/data/local/tmp/odji/sdr-canvas.bin` (analog project's).

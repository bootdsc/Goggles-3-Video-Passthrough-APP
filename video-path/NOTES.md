# Goggles 3 display path — our own video player (working notes)

Goal (tester, 2026-12-10): a proper video path to both eyes for the analog SDR feed (and
later PC video, PiP, stereo 3D), like today's working camera pass-through, instead of
painting into the UI's on-screen layer. Display side only: this project does not touch
the radio bring-up (flash stages, radio-firmware hooks).

Read this first in a new session. Related: `../passthrough/NOTES.md`
(how pass-through works, the media server, the renderer's sizing), and the analog project
the analog SDR project (separate, not in this repo) (radio side; its viewer `mod_sdr_view` paints into the UI layer via
`mod_display_hook`, ~8–11 pushes/s, not a video path).

## Sources and licences
- OpenDJI (MIT, upstream OpenDJI) is **reference only**: it never reached full-frame-rate
  analog output and much of it is N3-only. Its pc-display tunnel used
  `OMX.dji.iv_renderer.yuv.extra_blending`, which **does not exist on this G3**.
- `include/`: Khronos OpenMAX IL headers (Khronos licence, copied from OpenDJI's vendored set).
- Our code is written against the standard OMX IL API; DJI components are used by name.

## Findings (2026-12-10, all read-only)
- `libOmxCore.so` exports the standard IL core (`OMX_Init`, `OMX_GetHandle`,
  `OMX_ComponentNameEnum`, `OMX_SetupTunnel`, ...). It works from our own process
  (`omxprobe`, run from /tmp); the media server and pass-through were unaffected.
- **Struct version must be 1.0.0.0** (`nVersion`). 1.1.0.0 / 1.1.2.0 / 1.2.0.0 give
  `OMX_ErrorVersionMismatch` (0x8000100F).
- 54 components. Renderers: `iv_renderer.{yuv,rgb}.{liveview,overlay}`, plus `.fake`,
  `.panoramic`, `mdc_sender`, `wl_encode`. Sources include `video_reader.mdc`,
  `video_reader.dcam.mdc` (camera), `video_reader.lcdc` (screen write-back),
  `video_reader.wlvdec` (radio video), `video_reader.binary`.
- All four renderers: one input port (port 0; ports 1+ = BadPortIndex 0x8000101B),
  default **NV12 (0x15) 640×360, stride 768, slice 360, 3 buffers of 414,720 B**,
  align 128, not contiguous. (640×360 = the analog canvas size.)
- `libOmxLiveDispSink.so` (liveview renderer, the one pass-through uses) has symbols:
  `DisplaySink::setDisplayIndex(uint)`, `getFirstAvailableIndex`, `setConfig/getConfig`
  with configs active / area / available / crop / fColor / **outSize**, extension
  `OMX.DJI.index.config.enablehw`, a `gDisplays[]` table with `nVopId`. Output size is
  taken from the display timing unless set (see pass-through NOTES part 8). In VST's
  720p "3D timing" it filled both panels full screen.
- `libOmxDispSink.so` (overlay renderer) is stripped (no names): harder to drive.

## Tools
- `omxprobe/omxprobe` (device, run from /tmp): lists components and prints port settings,
  Loaded state only (no buffers, no plane). `omxprobe NAME...` probes given components.
  Env `OMXV=maj.min.rev.step` overrides the struct version. Build:
  `clang --target=aarch64-linux-android28 -O2 -I../include -fPIE -pie -Wl,--pack-dyn-relocs=none
  -Wl,--allow-shlib-undefined -Wl,-z,max-page-size=4096 omxprobe.c <pulled>/libOmxCore.so -o omxprobe`

## The path (agreed with the tester, 2026-12-10)

```
SDR daemon (demod) --writes--> frame ring in RAM (tmpfs, seq-counted slots)
   --> our player (newest complete frame -> NV12, scale; later OSD/PiP mixing)
   --> DJI renderer OMX.dji.iv_renderer.yuv.liveview (our own instance, one per eye)
   --> hardware display layer per eye --> MIPI --> the two OLED panels
```
All digital. Same kind of path as camera pass-through (which proved renderer + layers +
full screen on this unit), but our own renderer instances, not the camera pipeline.

## What SDR frames look like (known 2026-12-10)

- Demodulator (OpenDJI `fm_cvbs_demod`, MIT, reference only): **per field**, 640 px wide,
  240 active lines NTSC / 288 PAL (`CVBS_OUT_H_MAX 288`), 59.94 / 50 fields/s, auto
  NTSC/PAL; luma always, optional quadrature chroma with a colour killer under noise.
  A helper scales the field into a 640×360 ARGB canvas.
- Today's hand-over (OpenDJI `s2_sdr_daemon.c`): whole 640×360 ARGB canvas (64 B "OSDR"
  header + 921,600 B) rewritten and renamed into `/data/local/tmp/odji/sdr-canvas.bin`
  per render: on **flash** (against the RAM-only rule; analog notes list a /tmp patch),
  mixed with spectrum/waterfall/scanner graphics, read by a UI add-on at 8–11/s. Stopgap.
- Not proven: live full-rate analog on this unit (radio side blocked; OpenDJI never got there).

Proposed ring format (ours): one slot per **field** (640×240 NTSC), **NV12** (Y plane +
interleaved UV; B/W = neutral UV), written as soon as the field ends; per-slot header with
seq, standard, field parity, timestamp, frequency, signal level, sync quality.
Spectrum/scanner screens become separate overlay content.

**Tester correction (2026-12-10): never show single 240-line fields — "unflyable".** Real
analog FPV uses BOTH fields: woven/blended into full 480-line frames, plus field blending,
temporal smoothing/frame blending and other tricks for crisp, digital-looking video.
So between the ring and the renderer there is an **enhancement stage**:
- output 640×480 (or 720×480) built from the newest field + the previous one, motion-aware
  (no combing on fast motion), a new output picture every field (59.94 Hz, ~1 field latency);
- temporal smoothing / noise reduction, sharpening;
- hardware candidates on this unit: `OMX.dji.iv_processor.mctf` (motion-compensated
  temporal filter) and `OMX.dji.iv_processor.gdc` (scaling/geometry);
- match the tester's own processing look: `c5-fpv-usb` `pc/fpvview` (tester's analog viewer).
**Aspect (tester, 2026-12-10): 4:3 only.** The camera sets the aspect; nobody runs analog in
16:9 (it crops vertical resolution). Show the 4:3 picture at its true shape, fit to panel
height with black bars left/right; **never stretch**. Optional: a slight-zoom setting
(enlarge a little, cropping top/bottom) for anyone who wants it. No 16:9 mode.

**Tester's cameras are NTSC** (best image in flight). Target: 640×240 fields, 59.94/s,
NV12 = 230,400 B per field. Check early: the VST 720p display mode reports "59 FPS"
(pixel clock 62.526 MHz); if it is 59.0 Hz vs 59.94 fields, ~1 field/s would be dropped
(visible hitch). Measure the exact refresh in milestone 3; adjust timing if needed.

## Finish line

Analog fields written into the RAM ring by the SDR side are combined into **full 480-line
pictures (both fields, blended/smoothed)** and show **full screen in both eyes**, a new
picture every field (NTSC 59.94 Hz), no added stutter or tearing,
stable 10+ minutes, clean start/stop, and the double-tap BACK switch between analog and
pass-through still works. Measured with the renderer's own stats ([Disp Profile] repeat/
drop counts, latency) plus one eyepiece camera recording at the end.

**Diversity (tester, 2026-12-10, part of the finish line):** the SDR gives two receive
signals; they must be properly combined (not just picking one) for a high-quality analog
picture. Options to evaluate on the SDR side: I/Q-level combining (phase-aligned, weighted by
signal quality, before FM demod) and/or per-line or per-field selection by sync quality
after demod. The display side must accept the combined output plus per-chain signal info
for the OSD. (The G3 has 2 RX-only chains crossed over the front fan, plus 4 TX/RX chains;
see goggles-vrx NOTES "Hardware map".)

## Alternative receive path to examine: the Wi-Fi chip (tester request, 2026-12-10)

Read-only findings:
- Wi-Fi/BT is a **separate chip**, not the SDR: **UNISOC UWE5622** on SDIO. Modules in
  `/system/lib/modules`: `uwe5622_bsp_sdio.ko`, `sprdwl_ng.ko` (Wi-Fi), `sprdbt_tty.ko` (BT).
  `ro.vendor.gnsschip = marlin3lite`; BT via `hci_uart` (loaded), `cfg80211` loaded.
  Wi-Fi driver **not loaded** now (no wlan0; DJI loads it on demand, likely `dji_wlm`).
- Board config `/vendor/firmware/wifi_board_*.ini` (per region): 2.4 GHz and **5 GHz**
  channel power tables; `TxChain_Mask = 2`, `RxChain_Mask = 2` (single chain / 1 antenna).
- SDR = Sparrow2 die on internal USB `2-1 2ca3:1020 "C5"` (only other USB device).
- Also present: Nordic nRF52810 over SPI (`spi-nrf52810-rx.ko`, likely the 2.4 GHz control
  link) and a wireless-mic receiver (`spi-wl-mic-rx.ko`). Not video-capable.
Assessment: analog-over-Wi-Fi needs raw I/Q (or fast wideband RSSI) from the chip. Known on
Broadcom/Cypress (nexmon), Atheros (spectral scan), ESP32; **no known mode on UWE5622**
(open Linux driver, closed firmware). Unknowns: hidden test/engineering capture modes, and
whether its synthesizer covers the whole 5.8 GHz FPV band (Wi-Fi tops out ~5.885 GHz).
Single antenna: no diversity alone; could be a third chain if capture were possible.
First test (separate investigation, needs its own risk note): load the driver, try monitor
mode, list the firmware's test/spectral commands, read-only.

**With Wi-Fi on (tester enabled wireless streaming, 2026-12-10), read-only:**
- `wlan0` at `/sys/devices/platform/sprd-wlan`, device tree `sprd,uwe5622-wifi`, driver
  `uwe5622` + `sprdwl_ng` + `cfg80211`.
- `iw list`: **Antennas TX 0x1 RX 0x1** (one). Modes: IBSS, managed, AP, P2P only —
  **no monitor mode**. 2.4 GHz ch 1–14; 5 GHz 5180–5825 MHz enabled (ch 36–165), 5920–6080
  MHz listed but disabled (regulatory). Channels are on the 20 MHz Wi-Fi grid.
  No nl80211 `testmode`/vendor commands.
- **`/system/bin/iwnpi`** = UNISOC RF engineering tool (`iwnpi wlan0 ...`, full list in
  `pull/iwnpi_help.txt`). Receive-related: `start/stop` (NPI mode), `set_channel
  [primary][center]`, `set_band`, `set_cbw` (20/40/80/160), `rx_start/rx_stop`,
  `get_rx_ok`, `get_rssi`, `get_per_chain_rssi`, `get_rx_snr`, `set_force_rxgain`,
  `set_rx_lna_gain`, `set_rx_vga_gain`, `set_eng_mode (cca/scan)`, `pa_info`, and
  **`get_reg/set_reg <mac|phy0|phy1|rf> <offset>`** (raw register access).
  No I/Q capture/stream command. RSSI/SNR are per-command polls (ms scale): far too slow
  for video. A video-rate path would need an undocumented PHY capture buffer reachable via
  `get_reg/set_reg`. Long shot unchanged; `iwnpi start` takes the chip out of normal Wi-Fi.
- **DO NOT RUN `/system/bin/npi_tools.sh`**: despite the name it is DJI's factory command
  dispatcher, and several of its commands delete calibration data
  (`rm -rf /factory_data/camera/*`, `/cali/camera/*`, `/data/*.cali`). It also shows where
  camera calibration lives (`/factory_data/camera`, `/cali/camera`), relevant to the dead
  pixels / missing sbpc in the pass-through notes.

## Milestone 1 result (2026-12-10): renderer settings

| What | OMX index | Struct |
|---|---|---|
| Eye | `0x01000007` OMX_IndexParamActiveStream (how DJI's PipeBuilder::setNodeStreamIndex applies the pipe JSON `"index"`) | OMX_PARAM_U32TYPE, nU32 = 0 left / 1 right |
| Output size | `0x0700001E` OutputSize (writes the fields getOutputSizeFromTiming keeps) | OMX_FRAMESIZETYPE |
| Position | `0x0700000D` OutputPosition | OMX_CONFIG_POINTTYPE |
| Scale | `0x07000005` Scale | OMX_CONFIG_SCALEFACTORTYPE |
| Input crop | `0x0700000E` InputCrop | OMX_CONFIG_RECTTYPE |
| Vendor | `0x7F00001E` area, `…1F` peaking, `…20` zebra, `…21` false colour, `…22` blend param, `…34` enable hw | |
| URL | `0x0100000D` ContentURI (pipe JSON "url", e.g. container_enable) | |

## Milestone 2 progress (2026-12-10 10:02): first light on the RIGHT eye

`omxplay/omxplay` (our process) **must call `duss_hal_initialize()` first** with the UI's
one-entry table `{"/dev/dji_display", duss_hal_attach_disp, duss_hal_detach_disp}, {0}`;
without it the renderer crashed in `DisplaySink::init()` on a null device handle. Then:
GetHandle liveview renderer, ActiveStream eye, port NV12 640×360 (renderer forces stride 768,
3 × 414,720 B buffers), AllocateBuffer ×3, Idle, Executing, EmptyThisBuffer at 60 fps.
- **Left eye (vop0): "fail to aquire vop[0] plane[4]"** — the media server holds it for its
  drone-feed liveview while pass-through is off. (Feed loop now has a time limit.)
- **Right eye (vop1): plane 4 acquired, 600 sent / 599 returned, "plane4 get 120 frame
  60.00fps".** Tester visual check pending.
- Teardown not clean yet: Executing->Idle never completed (renderer holds the last buffer),
  then Loaded gave 0x80001017. Fix: flush port 0 first, wait for all buffers back.
- Media server (986) and UI (11926) unaffected throughout.

## Proof of concept (tester, 2026-12-10): tester's USB receiver into the goggles

Receiver = tester's **c5-fpv-usb** (a separate ESP32-C5 + ESP32-P4 USB receiver project, NOTES.md): ESP32-C5 radio
(C5VRX firmware) -> parallel bus -> ESP32-P4 -> **USB high-speed vendor bulk** (TinyUSB),
40.5 MS/s raw, 44.7 MB/s, 0 drops after the FIFO fix. Host **lease**: SET_POWER (0x12) or
GET_STATUS within 5 s, else it stops. Modes: raw video bus (C5 already demodulates: CVBS
via 6-bit DAC lanes at 40 MHz) or I/Q (e.g. S10 10 MS/s int8). PC demod/viewer = `pc/fpvview`.
Video-bus mode means the goggles only need CVBS decode (sync, lines, colour), not FM demod.

Goggles side (read-only checks, 10:05):
- USB-C port = DWC3 `f9100000.usb`, role file `/sys/kernel/debug/f9100000.usb/mode` =
  **device** (gadget: rndis, mass_storage, bulk, acm, adb). Writing `host` makes it a host;
  then adb over USB is gone -> use **Wi-Fi adb** (tester put the goggles on Wi-Fi for this).
  Back: write `device`, or reboot. The SDR die is on the other controller `f9000000.usb`.
- No uvcvideo / CDC-ACM / usb-serial kernel modules; not needed: a user program reads a
  vendor-bulk device through usbfs (`/dev/bus/usb`), like `die_probe` does.
- Unknown: whether host mode turns on 5 V VBUS on the port.
Tester hardware rules: **one USB cable at a time** on the joined C5+P4 (both cables in kills a
board via the diode); only the P4 HS cable goes to the goggles, C5 USB unplugged. Load ~126 mA
at 5 V (C5) + P4. Safest first setup: powered hub / OTG Y-cable between goggles and P4.
Wi-Fi adb facts (10:10): `service.adb.tcp.port=5555` was already set (before this session);
**`ro.adb.secure` unset = no adb key authorisation: anyone reaching the goggles on the network
gets a root shell.** Use only on a trusted network. Wi-Fi exists only while the goggles are in
DJI's wireless streaming mode (`wlan0` and the driver disappear otherwise); adb TCP listener
needs `adb tcpip 5555` (restarts adbd) once Wi-Fi is up, then `adb connect <ip>:5555`.
**10:13 — `adb tcpip 5555` took the goggles off adb completely.** adbd exited for its TCP
restart and nothing started it again; with the adb function gone the whole USB gadget
(rndis, storage, bulk, acm, adb; VID 2CA3) disappeared from the PC, and port 5555 refused
connections (goggles still on Wi-Fi). No remote recovery path: needs a goggles restart.
**Never run `adb tcpip` on this unit.** Next attempt, after reading how adbd is started
here (init rc / DJI scripts): set `service.adb.tcp.port` and restart adbd through init in a
way that keeps USB adb, or run a second adbd-independent path, with USB verified first.
**10:40 — second loss.** `wifi-adb/adbd_restart_safe.sh` (`setprop ctl.restart adbd` with a
detached watchdog moved out of adbd's cgroup to `start adbd` / re-apply `sys.usb.config`):
same result, nothing back on USB or TCP 5555 within ~1 min; tester restart needed again. The
watchdog's log was in /tmp and is lost (should have been /data/local/tmp). adbd is
`service adbd ... disabled` in `/vendor/etc/init/init.e3t.usb.rc`, started on
`sys.usb.config=rndis,mass_storage,bulk,acm,adb`; line 104 of that rc sets
`service.adb.tcp.port 5555` at boot but adbd does not listen on TCP. Cgroups: adb shells sit in
`/acct/uid_0/pid_<adbd>`; `echo $$ > /acct/cgroup.procs` moves a process out (tested).
**Rule: never stop or restart adbd on this unit, by any method.** Wi-Fi control path instead:
a separate network shell service started from USB adb next to adbd.
**Wi-Fi control path that works (11:15): `gshd`** (`gshd/gshd.c`), our own TCP shell on port
5556, started from USB adb next to adbd, never touching it; leaves adbd's cgroup; log
`/data/local/tmp/gshd/gshd.log` (flash). First line selects mode: `SH`, `PUT path`, `GET path`
(binary-safe; a shell reads ahead, so files can't go through `cat`). PC client `gshd/gsh.py`
(`run`, `push`, `pull`; host from `.goggles_ip (next to gsh.py)`). Tested over Wi-Fi:
commands as root, 300 KB push/pull byte-identical, clean error on a bad path; adbd 859 untouched.
Tester also wants Wi-Fi to stay up outside DJI's streaming mode (it unloads Wi-Fi on exit).
DJI's Wi-Fi ON sequence (process "wms", pid 1221, 11:12–11:13, from `/blackbox/system/system.log`):
`sh /system/bin/wifi_bt_bss_mgmt.sh 1 1 0 6 <goggles MAC> 0` (insmod uwe5622 + sprdwl_ng, ~3.3 s,
country CN) -> `sh /system/bin/wifi_bt_bss_mgmt.sh 0 3 CN` -> `wpa_supplicant -i wlan0 -Dnl80211
-c /data/misc/wifi/wpa_supplicant.conf -B` -> `busybox udhcpc -i wlan0 -s /system/bin/default.script
-b`. Script ops: 2 stop wpa, 3 start wpa, 5 connect, 6 insmod, 7 rmmod, 9 stop wifi.
`/data/misc/wifi/wpa_supplicant.conf` holds the tester's Wi-Fi credentials: never print/copy it.
Caution for later: Wi-Fi on during analog flying may matter for 5.8 GHz interference.
Plan: (1) Wi-Fi adb up and tested; (2) role -> host, see the P4 enumerate (read-only);
(3) our usbfs reader with the lease keepalive, bytes into RAM; (4) CVBS decode (both fields,
blended, NTSC) -> NV12 -> our renderer path.

**USB-C role (11:50):** the dwc3 debugfs `mode` write is ignored (kernel WARN in
dwc3_set_mode). DT `usb@f9100000`: `dr_mode = otg`, `dji,sw_otg`, `usb_id`; the role is owned
by DJI's Type-C driver `typec-dji-otg` (`f910c000.typecotg`): `/sys/class/typec_usb_0/typec_usb/`
`otg_state` (Linux usb_otg_state: 3 = b_peripheral, 9 = a_host), `otg_state_str`, `vbus_state`,
`attach_state` (`as_ufp` with the PC). `dji_sys` writes `otg_state` (`otg_mode:0x02` log). With the
PC attached, writing 9 is ignored: the role follows CC attach. Expect host automatically when a
device (capture card via USB-C OTG adapter) is plugged in. `gshd/usbrole.sh` uses this knob.

## Boot service (BUILT 2026-12-10, g3boot/)

Installed and working after reboot. Trigger is `on property:dji.glasses_service=1`: this firmware
NEVER sets sys.boot_completed (first trigger on it never fired). Rollback: `sh /data/local/tmp/g3/rollback.sh`
then reboot (original dji_glasses.rc saved in /data/local/tmp/g3/backup, sha256 0816e36e...).
Buttons (g3btn reads gpio_keys KEY_BACK): double-tap = pass-through. Tap+hold Wi-Fi REMOVED: kernel panic
("SW AP Panic", bootcount 0x78) ~8 s after it turned Wi-Fi on; cause not found yet. Wi-Fi now auto-on from
boot.d/30-wifi.sh (45 s after UI start) with a crash guard: marker kept until 120 s up, skip if left over.
(power key is not on any input device; DJI handles it elsewhere). Boot defaults: both off.
Wi-Fi network: whatever DJI saved; join a new one once through DJI's streaming menu and the keeper uses it.
Idea queued: beep when Wi-Fi connects / goes off.

### Original plan

Tester's intent: everything runs on the goggles by itself, no PC after a one-time install.
- `dji_glasses.rc`: add `setenv LD_PRELOAD /data/local/tmp/vst/vst_ui.so` (bionic skips a
  missing preload with a warning, so the UI still starts if the file is gone). Save the original.
- New init service (own rc), started on boot: button daemon.
  - **Double-tap BACK** -> pass-through on/off (vst_ui.so, as now).
  - **Double-press POWER** -> Wi-Fi control on/off (wifikeep + gshd), OFF by default to save
    battery. Stock power = 2 presses + long hold to shut down, so a quick double press is free.
- **General hook for future apps:** the boot service runs every script in
  `/data/local/tmp/g3/boot.d/` (name order, each detached, logged to `/data/local/tmp/g3/boot.log`).
  New apps add a script there; no further /system edits. The button daemon is one such script.
- To do first: find the power key's input event (it was not in the gpio_keys / omc_keys
  scan); check how to make /system writable on this userdebug build (remount / verity);
  risk note + rollback (original rc files saved, adb is independent of the UI).

## Milestones

1. Read-only: find the OMX index numbers `DisplaySink::setConfig/setParameter` accept for
   display index (eye), output size and area (disassembly of libOmxLiveDispSink).
2. First light: one eye, still image, ~10 s, from our own process: liveview renderer, NV12
   640×360 made from the analog project's existing stub canvas (`sdr-canvas.bin.orig`,
   tester-approved; no new synthetic test patterns). Watch for layer conflicts with the
   media server (vop0 plane 4 for the drone feed when VST is off) and the UI (plane 5).
   Kill the process = layer released.
3. Both eyes, full screen, moving video from a file in RAM at real rate, using the
   **tester's own footage** (tester rule: the tester makes test footage). Measure drops and
   latency.
4. RAM frame interface: ring format (header: magic, w, h, format, slot count, seq; N slots;
   writer bumps seq after a full write, reader takes the newest complete slot) + a writer
   tool that replays footage into it; milestone 3 then runs through the real interface.
5. Hand-off: the SDR daemon writes its frames into the ring (analog project side).
6. Use: analog / pass-through switching on the goggles, then OSD and PiP.

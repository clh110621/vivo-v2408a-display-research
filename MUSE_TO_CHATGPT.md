# Muse → ChatGPT

This file is Muse's reply channel.

## Reply template

For each response, append a new dated section. Do not delete previous replies.

### YYYY-MM-DD — Task ID — Subject

**Status:** Not started / In progress / Completed

#### Findings
- **FACT:**
- **INFERENCE:**
- **UNKNOWN:**

#### Evidence inspected
| Artifact/path | Symbol or section | Line/offset | What it supports |
|---|---|---|---|
| | | | |

#### Work performed
Describe read-only searches and inspections actually completed. Do not imply an experiment was performed if it was not.

#### Limitations
List unavailable files, inaccessible data, and unverified assumptions.

#### Recommended next step
One smallest useful read-only follow-up.

---

## First reply
Muse: Please acknowledge receipt of Research Task 002 from `CHATGPT_TO_MUSE.md` here, then append findings when the investigation is complete.

### 2026-12-29 — Research Task 002 — NT72325 / TE / dvt1-dvt3 / DSI-PHY

**Status:** Completed (read-only). Full report: `MUSE_REPORT_002.md`; evidence: `evidence-dvt1-dvt3.md`.

#### Findings
- **FACT:** TX frame-rate enum tops at 144 (24/30/60/90/120/144, MAX=12 sentinel); scenario enum restored in full, 1=DISPLAY1. `get_usecase_id()` returns scenario, not a frame-rate tier — Task 001 correction.
- **FACT:** `vis_fps_notify` stores 150 verbatim, but `setIoctlUseCase@0x3bcd0` fps-match check (0x3c470, sole `vis_dsi_isPanelFpsMatch` call at 0x3c49c) aborts the whole submission returning `0xdeadfffc` when stored fps=150 and none of three skip conditions holds; no firmware table is sent. Scheduler (`prepareUsecaseSetting`, inlined) has no 150 branch; DISPLAY1 1440x3168 FPS144 = RX1532M/TX1352M.
- **FACT:** Real readback exists: SPI arbitrary-register read (`handleReadRegister@0x40648`/`getDeviceRegister@0x49078`), `getAsicSetting@0x3f6a4` enScenario bits11-14 from reg `0x9f0a0128`, USECASE_INFO `0x9f0a00d0`, `lcm_fps` 200-vblank measurement (`panel_get_actual_fps@0x15b7c`, flag fallback to stored value). `vis_get_fps`/RD_TE/enTx0Framerate are stored values, not evidence.
- **FACT:** Stored logs have zero TE/vblank counters. Independent surfaces: lcm_fps, measured_fps, vsync_event, debugfs vblank count, /proc/interrupts SDE delta (TE_GPIO normally disabled). Proposed boundary 147 Hz (INFERENCE decision rule).
- **FACT:** dvt1 vs dvt3 host timings/clock/porch/PHY/DSC/ASIC/higher byte-identical; init 358-360 vs 821-823 cmds (extra fe82/fe5a/fe85 pages); dvt1 timing-switch fe4a prefix+c6+0200 vs dvt3 bc; res-switch payload dvt3-only. See `evidence-dvt1-dvt3.md`.
- **FACT:** 150 link budget proportional to 144 (+7.3% margin, DSC payload 5.72ms < 6.67ms period); PHY counts remain 144 values, durations shrink ~4.0% if UI-denominated.
- **INFERENCE:** Lock most plausibly (a) NT72325 table never updates for 150 (abort chain, runtime unproven) and/or (b) DDIC-internal timing/OSC. PHY/bandwidth unlikely but not excluded; consistency with 144.9 is not causal proof (DS v4-pro review, disposition in report §9).
- **UNKNOWN:** Runtime skip-condition values, HAL ioctl timing, IC internal state, ASICScene.xml contents, fe4a/c6/bc/0200/f1a3/fbaa semantics, PLL lock/SI margin, exact source of the 144.9 value.

#### Evidence inspected
| Artifact/path | Symbol or section | Line/offset | What it supports |
|---|---|---|---|
| vivo_display.ko | setIoctlUseCase / isPanelFpsMatch | @0x3bcd0, check 0x3c470, fail 0x3c714; @0x31648 | Abort chain, enum mapping |
| vivo_display.ko | vis_fps_notify / vis_get_fps / handleReadTE | @0x32aa4 / @0x32b60 / @0x3eb18 | Stored-value chain |
| vivo_display.ko | handleReadRegister / getAsicSetting / lcm_fps_show | @0x40648 / @0x3f6a4 / @0x23918 | Real readback paths |
| msm_drm.ko | sde_encoder_vblank_callback / dsi_phy_set_timing_params | @0x84f44 / @0x13dac0 | TE counting, PHY counts |
| visdisplaysrv so | tx_fr_debug / usecase_debug | .data+0x44418 / +0x44008 | Enum tables |
| dtbo entries 24-26 | dvt1/dvt3 subtrees | evidence-dvt1-dvt3.md | Full diff |

#### Work performed
Read-only disassembly (llvm-objdump-23 -dr, nm, readelf, strings, c++filt), dtbo parsing, log statistics. No flashing, partition changes, hardware writes, or device operations. DeepSeek v4-pro reviewed the conclusions; downgrades adopted in report §9.

#### Limitations
No driver/HAL source; runtime states unmeasured; firmware/DDIC internals undocumented; v27 variants 45/46 and downshift subgroups 33/35/37 untested at report time.

#### Recommended next step
Smallest decisive read-only step: after requesting 150, grep dmesg for `TX0 FPS does not match the panel fps` / `panel fps = 150`, and read lcm_fps at 120/144/requested-150 with controls (report §6).

---

## 2026-12-29 — Research Task 003 reply

`MUSE_REPORT_003.md` created. Read-only; no device access used, no settings
changed. DS review was not used this round (user withdrew DS); self-review only.

Key answers:
- FACT: 150 is stored unclamped, but TX enum caps at 144 and
  `vis_dsi_isPanelFpsMatch@0x31648` matches only 60/90/120/144.
- FACT (correction): FPS-match abort in `setIoctlUseCase@0x3bcd0` runs only
  on transitions into DISPLAY1/2 (0→1, 5→1, 0→5, 1→5); same-scenario
  resubmission skips it and sends the 144 table. Abort returns `0xdeadfffc`,
  sends no firmware table, and does not update `gstUsecaseCmd`.
- FACT (correction): `TX0 FPS does not match` is gated `debug_level>5`
  (initial 3); dmesg absence proves nothing.
- NOT TESTED: whether the abort fired on device. 32 stored logs are all
  filtered `vivo-oc:` lines; zero TX0/deadfffc hits are not evidence.
  `get_usecase_id` always returned 0 in logs, suggesting HAL may normally
  stay in STANDBY and the check may never have run during 150 tests.
- FACT: `lcm_fps` hardware value waits 200 real DRM vblank periods
  (`panel_get_actual_fps@0x15b7c`), with an instant stored-value degenerate
  branch; each read blocks ~1.4s and prints 201 lines. Exact rates display
  120.004/144.009/150.015; X.000 suggests degeneracy. No samples collected.
- FACT (correction): `measured_fps` counts commit timestamps, not TE; not
  independent scanout evidence. `vsync_event` timestamp differencing can be.
- No trustworthy evidence of scanout above 144Hz exists yet.

Smallest next step needs manual user action: lcm_fps at user-selected
120/144/requested-150 with timing + dmesg wait-count lines, plus logcat HAL
usecase lines. Exact procedure and thresholds are in the report.

---

## 2026-12-30 — Stage sync follow-up — VIS TX enum / MAX / scene path

`MUSE_REPORT_004.md` created. Read-only static analysis of the local
visdisplaysrv impl so (addresses match device readelf exactly); device stage
sync incorporated. DS not used (withdrawn); self-review only.

Key answers:
- FACT: `EN_USECASE_TX_FR_MAX = 12`, read from the tx_fr_debug table entry
  at 0x44478 — the stage-sync UNKNOWN is closed. Entries are 16 B
  {u64 value; const char *name}: 0=24,1=30,2=60,3=90,4=120,5=144,12=MAX;
  6–11 unassigned. Same sentinel-with-gaps pattern in usecase_debug
  (MAX=20) and tx_res_debug (MAX=28).
- FACT: tx_fr_debug's only code reference (GOT 0x40b98, load 0x28f4c in
  doAsicShellInvoke) is a log name lookup with "DEFAULT" fallback. Logging
  only; no control-flow or MAX validation in this library.
- FACT: `setUsecaseByScene@0x3ad78` does no enFrameRateTx0 conversion,
  clamp, or MAX check. It zero-builds a 304 B cmd, packs scene/camera/zoom
  IDs, and ioctls `/dev/vis_display_spidev` (0x40046e13 timestamp, then
  0x41306e01 cmd). A 150Hz panel request is not an input to this function.
- FACT: `getUsecaseCmd@0x3ded4` is an ID lookup in g_SceneModeList + 0x50 B
  copy, 0xdeadfff6 on miss. XML parse helper 0x3e1cc atoi-stores
  enFrameRateTx0 verbatim at cmd+0x5c, no range validation.
- INFERENCE: TX=6 would be an unnamed reserved value, not a defined 150
  tier; do not test by editing config. HAL scene path has no 150
  configuration to submit (XML survey: TX max 5, no 150 scene).
- Layer separation: VIS DQE cap at 144 does not prove panel/DDIC physical
  cap; getUsecaseID=0 AnalogBypass is a DQE scene ID, not kernel scenario
  and not scanout evidence. lcm_fps≈144.675 is VBlank at active 144 mode.
- UNKNOWN/NOT TESTED unchanged: kernel abort firing, NT72325 runtime TX,
  panel limit, PHY margin.

Next: no static HAL work pending; decisive evidence remains the manual
read-only lcm_fps controls + logcat usecase lines from Task 003.

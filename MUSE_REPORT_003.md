# Research Task 003 — NT72325 submission path and real scanout verification

Date: 2026-12-29. Read-only. No device access used, no refresh-rate change, no
flashing, partition, register, or module operation. Artifacts inspected:
`vivo_display.ko`, `msm_drm.ko`, vendor Novatek visdisplaysrv `.so`,
`MUSE_REPORT_002.md`, `ANALYSIS.md`, and 32 stored `vivo-oc*.txt` logs
(4612 lines) plus other stored text logs.

## Executive conclusion

- **FACT**: A 150 request is stored unclamped by `vis_fps_notify`, but the
  NT72325 TX framerate enum has no 150 value (caps at 144, MAX=12 sentinel),
  and `vis_dsi_isPanelFpsMatch` only matches 60/90/120/144.
- **FACT (correction to Task 002)**: the FPS-match abort does not run on every
  submission. It runs only when entering DISPLAY1/DISPLAY2 from STANDBY or the
  other display scenario (0→1, 5→1, 0→5, 1→5). Same-scenario resubmission
  skips the check and the 144 table is sent as usual. Either way the IC stays
  on a 144 table; this is compatible with ~144.9 readings but is not causal
  proof (DDIC side not excluded).
- **FACT (correction to Task 002)**: the `TX0 FPS does not match` log is gated
  by `debug_level>5` (initial value 3), so it does not print by default.
  Absence of that line in dmesg proves nothing.
- **NOT TESTED**: whether the abort ever fired on the real device. All stored
  logs are filtered `vivo-oc:` lines and structurally cannot contain VIS
  kernel logs; zero hits are not evidence.
- **FACT**: `lcm_fps` hardware value is a genuine DRM-vblank-timed
  measurement (200 vblank periods), with a stored-value degenerate branch.
  No stored 120/144/150 `lcm_fps` samples exist.
- **FACT (correction)**: `measured_fps` counts commit timestamps, not
  vsync/TE, so it is not independent scanout evidence.

## A. Exact submission path

### FPS storage side (FACT, offsets in vivo_display.ko .text)

`dsi_panel_switch` (msm_drm, passes vivo+0x484) → `nvtchip_fps_notify@0x5698`
→ `vis_fps_notify@0x32aa4`: returns 0 if `gbNvtICDisable!=0`; returns
`0xdeadfffc` if `gpstVisDsiStatus==NULL` (0x32b04); otherwise stores the value
unclamped at `[gpstVisDsiStatus]` (0x32b48). 150 is stored as 150.
`vis_get_fps@0x32b60` returns that stored value (fake readback).

### Usecase submission side (FACT)

1. HAL `.so`: `C_ASIC_SceneController::setUsecaseByScene@0x3ad78` /
   `C_ASICModule::doAsicShellInvoke@0x22d7c` open `/dev/vis_display_spidev`
   and issue `ioctl(fd, 0x41306e01, struct)` at so 0x28680 / 0x29e14 /
   0x3b360. Request fields come from an ASICScene.xml scene table
   (XML content UNKNOWN, not obtained).
2. Kernel: `ioctl_vis_display@0x39778`, WR_USECASE handler at 0x3b538 calls
   `setIoctlUseCase(user_ptr)`; its return value is the ioctl return value.
3. `setIoctlUseCase@0x3bcd0` (10732B): copy_from_user 304B to sp+0x160
   (failure returns `0xdeadffff`); enScenario=w20, enFrameRateTx0 from
   struct+0x5c to local [sp+0x14c] (0x3be34); w19=`genPreScenario`.
   Scenario-transition flag computed at 0x3c060–0x3c170 (below).
   If spidev is NULL it logs "There is no spi data" and returns 0 without
   reaching the FPS check (0x3c400).
4. FPS-match check at 0x3c470, then prepareUsecaseSetting inline branches
   from 0x3c4a4 (scenario × ResTx0 × `enFrameRateTx0==5`, e.g. DISPLAY1
   1440×3168 FPS=144), SPI submission, and on success writeback to
   `gstUsecaseCmd` from 0x3dce0.

### Branch conditions verbatim (FACT)

```
ldrb w8,[gbEnableSkipFpsCheck]      ; .bss+0x1e84
cbnz w8, 0x3c4a4                    ; !=0 skip
ldrb w8,[gu8TESource]               ; .bss+0x2004
tbnz w8,#0, 0x3c4a4                 ; bit0=1 skip
ldr  x8,[gpstVisDriverStatus]; ldrb w8,[x8,#0x204]
cbz  w8, 0x3c4a4                    ; ==0 skip
ldr  w0,[sp,#0x14c]                 ; enFrameRateTx0
bl   vis_dsi_isPanelFpsMatch        ; 0x3c49c, only call site
tbz  w0,#0, 0x3c714                 ; bit0=0 -> failure path
```

- `status+0x204` is computed inside this function before the check: cleared,
  then set to 1 only for transitions 5←1 (0x3c148), 5←0 (0x3c100),
  1←5 (0x3c164), 1←0 (0x3c12c). Same-scenario resubmission (1→1, 5→5) and
  submissions to STANDBY(0) leave it 0, so the check is skipped. These are
  the only four writes to +0x204 in the module.
- `gbEnableSkipFpsCheck` is written only by factory `step_test@0x4b3dc`;
  `gu8TESource` only by a factory-mode ioctl (0x3b274). Both default 0.
  **INFERENCE**: in normal use both are 0 and only the transition decides.
  Runtime values **NOT TESTED**.
- `vis_dsi_isPanelFpsMatch@0x31648`: NULL status returns 0; matches enum
  4↔120, 3↔90, 2↔60, 5↔144 (0x316dc–0x31718); stored fps 0 or 360 returns
  1; otherwise logs `panel fps = %u, setting fps = %d` (debug>4) and
  returns 0. Enums 0/1 (24/30) and any unknown enum never match unless
  stored fps is 0/360.
- Failure path 0x3c714: TX0 string at .rodata+0x154ee, only xref here
  (0x3c728), function name "setUseCase", line 1172. Printed only when
  `debug_level>5`; initial debug_level=3 (.data+0x1984), so by default only
  a placeholder is printed. Returns `0xdeadfffc` (0x3c738–0x3c740) via the
  normal tail at 0x3c434. Prepare/submission code never runs; no firmware
  table is sent.
- HAL handling of the error: in `setUsecaseByScene` (so 0x3b388), nonzero
  return with enScenario==0 is logged as analog-bypass failure and cleared;
  with enScenario!=0 it is reported upward. **INFERENCE**: the abort may be
  swallowed or surfaced depending on scenario. **NOT TESTED** (no logcat).

### Requested vs selected values (FACT: separate, failure does not update)

- Request: HAL stack struct → kernel stack copy, single-call lifetime.
- Selected: `gstUsecaseCmd` (.bss+0x1eac, 304B) + `genPreScenario`
  (.bss+0x1ea8), written only on the success path from 0x3dce0
  (`genPreScenario=w20` 0x3dd00, enFrameRateTx0→`gst+0x5c` 0x3ddb4).
  The FPS abort returns before writeback, so selected state keeps the last
  successful value and a retry is the same transition and aborts again.
- Stored panel fps (150) and `gst+0x5c` (last successful TX enum) are
  independent stores; neither writes the other.
- TX enum table (so .data+0x44418): 0=24, 1=30, 2=60, 3=90, 4=120, 5=144,
  12=MAX. No 150.

## B. Runtime observability

- **FACT**: 32 stored `vivo-oc*.txt` logs, 4612 lines, all filtered
  `vivo-oc:` lines. Searches: `deadfffc`/`TX0`/`does not match`/`panel fps`/
  `setIoctlUseCase`/`WR_USECASE`/`enFrameRate` = 0 hits; `mismatch` = 1 hit
  (ko's own validation FAIL, unrelated); `usecase` 191 lines and `nvtchip`
  304 lines, all ko diagnostics. Other stored txt/log files also have zero
  TX0/deadfffc hits.
- **FACT**: indirect data in logs: `fps_notify diag arg=` 150×33, 144×38,
  120×5, 60×1 (150 really was notified); `get_usecase_id return=0` ×76, no
  other return value.
- **INFERENCE**: gst[0] was 0 (STANDBY) in those periods, so the HAL may
  normally not submit DISPLAY1 (MEMC off), in which case the FPS check may
  never have run during 150 tests at all.
- **UNKNOWN / NOT TESTED**: actual HAL scenario sequence on device,
  ASICScene.xml enFrameRateTx0 values, runtime flag/debug values, whether
  the abort ever fired. Runtime testing was unavailable in this task by
  design (no device access assumed, no setting changes allowed).
- **FACT**: unfiltered dmesg still cannot show the TX0 line at default
  debug level. Useful runtime discriminators would be logcat HAL
  `cmd start/end: enScenario(%d)…enFrameRateTx0(%d)` lines, the
  analog-bypass-fail line, or `get_usecase_id` return changes around a
  user-selected 150 request.

## C. lcm_fps validity

### Implementation (FACT, vivo_display.ko)

- `lcm_fps_show@0x23918`: software fps = `[panel+0x454]`; hardware fps from
  `panel_get_actual_fps`; te fps = `1000000/[panel+0x640]` (single stored TE
  interval, only shown when `[[panel+0x6e8]+4]==1`).
- `panel_get_actual_fps@0x15b7c` degenerate branch: if `[panel+0x6e8]`
  non-NULL and its +0x18 byte nonzero, returns stored `[panel+0x454]`
  instantly, displayed as `X.000HZ`.
- Measurement branch: `__drm_wait_vblank(panel,1,1)`, ktime t0,
  `__drm_wait_vblank(panel,200,1)`, ktime t1;
  `period_us = ((t1-t0)ns/1000)/200` truncated;
  `milli_fps = 1000000000/period_us` when period_us ≳1000, else 0.
- `__drm_wait_vblank@0x8ec8`: loops `drm_crtc_wait_one_vblank`, one printk
  per iteration (`wait count(%d)`, .rodata+0x14996), ignores wait return
  values. Chain: TE IRQ → `sde_encoder_vblank_callback@0x84f44` (msm_drm) →
  `sde_crtc_vblank_cb@0x69cd4` → `drm_crtc_handle_vblank`. It counts DRM
  vblank events, not commits, SF frames, or mode-table values.
  **INFERENCE**: in command mode TE follows panel scanout, so this measures
  panel rhythm; **UNKNOWN** whether idle/AVR/self-refresh modes synthesize
  vblank decoupled from optical scanout.
- Quantization: period truncation biases readings high; exact rates display
  as 90.000 / 120.004 / 144.009 / 150.015. An exact `X.000` (except 90)
  looks more like the degenerate branch than a measurement.
- Side effects (FACT): each read blocks ~201 periods (144≈1.40s,
  150≈1.34s, 120≈1.68s), emits 201 printk lines, holds a vblank reference.
  Not suitable for high-frequency polling. The 201 `wait count` lines plus
  elapsed time prove the measurement path ran; instant return + X.000 + no
  new lines means degenerate/failed and the value must be discarded.
- Failure modes: power-mode flag ⇒ 0.000; crtc/vblank failure ⇒ 0.000;
  TE stopped (screen off/LTPO idle): each wait times out (~100ms, upstream
  DRM core behavior, **INFERENCE**) and is ignored, giving a fake ~10Hz
  after ~20s. Missed vblank during printk/scheduling underestimates by
  ~0.5% each. Mid-measurement mode switch gives a 200-period average.
- Degenerate flag semantics **UNKNOWN** (struct owned by another module);
  fallback `[panel+0x454]` is written 30/120/144 inside vivo_display, so a
  degenerate read under a 150 request may show 144.000, not 150.000. Judge
  degeneracy by timing + dmesg, not by value matching the request.
- Node path **INFERENCE** `/sys/lcm/lcm_fps`; exact path **UNKNOWN**,
  confirm on device with find before reading.

### measured_fps / vsync_event (FACT, msm_drm.ko)

- `measured_fps_show@0x7326c` reads a 1000-entry timestamp ring
  (crtc+0x1198) written by `sde_crtc_commit_kickoff@0x64c04` on each commit.
  It is commit rate, not TE/scanout. If SF commits at 150 while the panel
  scans 144 it can show ~150. Not independent evidence.
- `vsync_event_show@0x7316c` outputs last vblank timestamp ns
  (crtc+0x1170) and AVR_STATUS; repeat reads have no side effect.
  **INFERENCE**: multi-second timestamp differencing is a usable second TE
  rate evidence (10s Δ≈1440 vs 1500 events).

### Fake readbacks (FACT, confirms Task 002)

`vis_get_fps`/`nvtchip_get_fps@0x5f5c` return stored notify value;
`handleReadTE@0x3eb18` returns the same stored value, not a TE measurement;
`getAsicSetting@0x3f6a4` enScenario is a real SPI register read
(0x9f0a0128) but enTx0Framerate in the same output is stored state
(.bss+0x1f08).

### Samples

- **FACT / NOT TESTED**: no `lcm_fps`, `hardware fps=`, `measured_fps`,
  `VSYNC=`, or `wait count` samples exist in any stored log. 120/144/150
  comparison has not been collected; no values are fabricated here.

## D. Evidence quality

- Requested FPS (150, stored), selected usecase FPS (≤144 enum), DSI/host
  clock (programmed 1595833333 in earlier tasks), vblank-derived FPS
  (lcm_fps, uncollected), TE-derived FPS (single-interval stored value),
  and physical panel refresh (never optically measured) are distinct.
- **FACT**: there is currently no trustworthy evidence of actual scanout
  above 144Hz. The ~144.9 figure is a system-side frame-rate reading, not
  TE or optical measurement.
- dvt1/dvt3 evidence was kept separate in Task 002 and is unchanged here;
  this task's NT72325/lcm_fps findings are panel-variant independent
  driver/HAL facts.

## Remaining uncertainties and smallest next read-only step

UNKNOWN: HAL scenario sequence and ASICScene.xml values on device; runtime
skip-flag/debug values; whether the abort fired; lcm_fps degenerate-flag
state and exact sysfs path; AVR/idle vblank synthesis.

Smallest next step (manual user action required, not performed here):
with the screen awake, fixed brightness and animation running, read
`lcm_fps` once at user-selected 120 (expect ≈120.004, ~1.68s, 201 new
`wait count` dmesg lines) to prove the measurement path, then 144
(≈144.009), then user-selected requested-150 (≥149.0 ⇒ real 150;
143.5–145.0 ⇒ still 144; 147 boundary). In parallel capture logcat HAL
usecase lines around the 150 selection. Do not use dmesg TX0 absence or
measured_fps as evidence.

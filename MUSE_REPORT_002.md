# Muse Research Report 002

**Task:** Research Task 002 — NT72325 usecase handling, TE/vsync independent evidence, RM69390 dvt1 vs dvt3, DSI/PHY timing, NT72325 firmware/scheduling tables
**Status:** Completed — read-only inspection only
**Method:** Read-only disassembly of stock `msm_drm.ko` / `vivo_display.ko` / `vendor.novatek.hardware.visdisplaysrv_1.0-impl.so`, dtbo entry 24–26 extraction, and existing device logs. No flashing, partition changes, hardware register writes, or unreviewed device operations.

> **FACT** = directly observed in cited artifact. **INFERENCE** = reasoned from cited evidence. **UNKNOWN** = not established.
> Offsets are `.text` offsets in the relocatable stock modules. Line numbers refer to this round's relocation disassembly (`vivo.r.asm`, `msm.r.asm`, `so.dem.asm`, held locally) or to `evidence-dvt1-dvt3.md` in this repository.

## 0. Executive summary — where the 144.9 vs 150 difference most likely originates

- FACT: 150 Hz has **no legal representation anywhere in the NT72325 chain**: the TX frame-rate enum tops out at 144, the firmware-table scheduler has no 150 branch, and — new this round — once panel fps is notified as 150, the next HAL usecase submission **aborts entirely at a kernel fps-match check** and no firmware table is sent at all (unless one of three skip conditions holds at runtime; runtime state unmeasured, §1.2).
- FACT: Correction to Task 001: `get_usecase_id()` returns a **scenario** enum (1 = DISPLAY1), not a frame-rate tier. The `==1` gate in `nvtchip_notify_fps_by_mipicmd` is unrelated to 150.
- FACT: Real readback paths exist and were previously missed: SPI arbitrary-register read ioctl, `getAsicSetting` enScenario bits from register `0x9f0a0128`, USECASE_INFO poll register `0x9f0a00d0`, and vivo's own `lcm_fps` sysfs which measures hardware fps over 200 vblanks. Conversely `vis_get_fps` / RD_TE / `enTx0Framerate` are stored notification values — fake readback, must not be cited as evidence.
- FACT: Existing logs contain zero TE/vsync/vblank counters; scanout rate cannot be derived from them. But a ready-made independent measurement surface exists (`lcm_fps`, §2) needing no ko and no writes.
- FACT: dvt1 vs dvt3 host timings, clocks, porches, PHY timings, DSC, higher/normal/ASIC payloads and 8a/cb/49 tier values are byte-identical. Differences: dvt3 init is ~3.3× larger (821–823 vs 358–360 commands, extra fe82/fe5a/fe85 pages and 22 long tables), dvt1 timing-switch carries an fe4a prefix + c6 triple + trailing `0200` that dvt3 never writes, and res-switch payloads exist only in dvt3. Full diff: `evidence-dvt1-dvt3.md`.
- FACT: DSI link budget at 150 (1595.8 Mbps/lane, DSC payload 5.72 ms vs 6.67 ms scan period, +7.3% margin) is proportionally identical to 144. PHY timing counts stay at the 144 DT values (absolute durations shrink ~4.0% if UI-denominated). INFERENCE: neither clock, bandwidth, porch, DSC nor PHY counts explain a clean lock at ~144.9 Hz; PHY/SI faults would present as link errors/artifacts, not a stable 144.9.
- INFERENCE: The lock is therefore most plausibly (a) NT72325 firmware table never updating for 150 (fps-match abort, §1.2) leaving the IC on its 144 table while DDIC registers are pushed, and/or (b) DDIC-internal timing/OSC configuration the extrapolated values do not move. Neither is proven. The smallest decisive read-only tests are in §6.

## 1. NT72325 usecase enumeration, 150 handling, actual-state readback

### 1.1 Enumerations (complete, restored from debug tables)

- FACT: TX frame-rate enum (`tx_fr_debug` table, so `.data+0x44418`, 16 B/entry): `0=24, 1=30, 2=60, 3=90, 4=120, 5=144, 12=MAX` (MAX is a sentinel, not a tier). No 150.
- FACT: `vis_dsi_isPanelFpsMatch@0x31648` (vivo_display.ko, vivo.r.asm 66406–66509) maps enum 2/3/4/5 → 60/90/120/144; unknown enums never match.
- FACT: Scenario enum (`usecase_debug`, so `.data+0x44008`): `0=STANDBY, 1=DISPLAY1, 2=ISP_RECORD1, 3=ISP_RECORD1B, 4=ISP_RECORD2, 5=DISPLAY2, 6=DISPLAY3, 7=DISPLAY3B, 8=ISP_RECORD3, 9=ISP_RECORD4, 10=DP_RECORD1, 11=DP_RECORD2, 12=TRANSCODING1, 13=DISPLAY3B_PURE_UI, 14=ISP_RECORD4_PURE_UI, 15=2_PASS_MODE, 16=STANDBY_MODE, 18=SCREEN_RECORD, 19=TRANSCODING2, 20=MAX`.
- FACT: `getCurrentUsecaseID@0x38544` returns `gstUsecaseCmd` (`.bss+0x1eac`, 304 B) field `enScenario`; `vis_display_get_CurrentUsecaseID@0x38554` (vivo.r.asm 76438–76481) returns 1 under a special flag combination (`+0x1c==0 && +0xf8!=0`), else enScenario. `nvtchip_get_usecase_id@0x56c8` wraps it. **Task 001 correction:** the mipicmd gate `usecase_id==1` means "scenario DISPLAY1", not a frame-rate condition; variant 29 forcing it to 1 proved only that the ASIC payload then transmits.

### 1.2 How a 150 request is handled — the fps-match abort (new)

- FACT: Notification storage does not clamp: `nvtchip_fps_notify@0x5698` → `vis_fps_notify@0x32aa4` (vivo.r.asm 68257+) stores the argument verbatim into `gpstVisDsiStatus[0]` (unless `gbNvtICDisable`); `vis_data_rate_notify@0x32d68` likewise stores at +0x70. So 150 *is* stored. `dsi_panel_switch` notifies `[vivo+0x484]` at msm 0x17ea94 (msm.r.asm 477657); `dsi_display_set_mode` calls `nvtchip_fps_init` (0x169c5c) and `nvtchip_data_rate_notify` (0x169c68).
- FACT: The block is one layer later. `setIoctlUseCase@0x3bcd0` (10732 B, vivo.r.asm 81653–85145; `prepareUsecaseSetting` inlined, no separate symbol) at 0x3c470 performs an fps-match check, skipped only if `gbEnableSkipFpsCheck != 0`, or `.bss+0x2004` bit0 set, or `gpstVisDriverStatus+0x204 == 0`. Otherwise it calls `vis_dsi_isPanelFpsMatch` with the request's `enFrameRateTx0` (struct offset 0x5c) at 0x3c49c (vivo.r.asm 82254) — the module's only call site.
- FACT: With stored panel fps = 150, enum 5 (144) mismatches and unknown enums mismatch; only stored fps 0 or 360 pass. Failure path 0x3c714 logs `TX0 FPS does not match the panel fps` (source line 1172), returns `0xdeadfffc`, and **the whole setUseCase aborts — no firmware table is sent**. This is one layer earlier than Task 001's "fallback to 144 usecase": the IC does not receive a 144 table; it receives nothing and stays on its previous table.
- FACT: Request struct is 304 B (0x130); `NVT_IOC_WR_USECASE = 0x41306e01`; `ioctl_vis_display@0x39778` (vivo.r.asm 78163–81085) checks `(cmd & 0xff00)==0x6e00`.
- INFERENCE: If none of the three skip conditions holds at runtime, then after switching to the 150 mode the next HAL WR_USECASE (scene change, MEMC toggle, camera, …) aborts and the NT72325 remains on its prior (144) table while DDIC registers are pushed to 150 extrapolations — consistent with "system accepts 150, reading stays ~144.9", but not proof of the mechanism.
- UNKNOWN: Runtime values of the three skip conditions; when the HAL actually issues WR_USECASE relative to mode switches. Both are decidable read-only from dmesg (`TX0 FPS does not match` / `panel fps = 150` lines) — §6 step 1.

### 1.3 Firmware-table scheduling (Task item 5)

- FACT: `prepareUsecaseSetting` branch keys: scenario (DISPLAY1/DISPLAY2/PassThrough) × ResTx0 × (`enFrameRateTx0 == 5`). All ~40 branch log strings enumerated: only FPS=144 and FPS 60/90/120 branches exist; **no 150 branch**. (`150[31:24]`-style strings are register-offset names 0x150/0x154/0x15c, not frame rates.)
- FACT: This device's branch: DISPLAY1, 1440×3168, enum 5 (0x3c8bc, vivo.r.asm 82618+, log `DISPLAY1, ResTx0==1440x3168 FPS=144`, source line 618): RX datarate 1532M, TX datarate 1352M. DISPLAY2 same values (0x3c988). Enum != 5 falls to lower-rate branches. Others restored: 1260×2800 FPS144 RX1129M/TX1490M; 1440×3200 FPS144 1590M; PassThrough FPS144 831M, FPS60/90/120 647M/810M.
- FACT: After datarate selection (0x3cb78+) scenario/res/format/frameRate are packed byte-wise into an API command (register groups 0x150/0x154/0x15c) and sent via `sendDeviceBurstCommand`/`setDeviceRegister`/`sendDeviceCommand`, then status-polled: `0x9f0a009c` expect 2; `0x9f0a000c` expect `0x72317777`; `0x9f0a00d0` expect `0x5a000000`/`0x5a210000` (mask 0xffff0000); `0x9f0a00d4` expect `0x5a320000`. Trigger `sendDeviceCommand(15, 0xf7/0xf9, …)`.
- FACT: Userspace scheduling: usecase structs are memcpy'd from scene metadata; `C_ASIC_SceneController::setUsecaseByScene@0x3ad78` (so.dem.asm 27822–28417) and `C_ASICModule::doAsicShellInvoke@0x2d7c` issue WR_USECASE from three sites (so offsets 0x2866c, 0x29e00, 0x3b350). Scene tables load from XML: `/vendor/etc/dqe/ASICScene.xml` (so.str 0xbac1), plus ASICPCC/ASICPanel/ASICCamera/ASICCameraZoomRatio XMLs. Firmware blobs: `/vendor/firmware/maincode.bin`, `maincode_db.bin`, `maincode_pd2307.bin`, etc., loaded/verified over SPI.
- UNKNOWN: Contents of ASICScene.xml (on vendor partition, not obtained); whether so-side `enFrameRateTx0` is always 5 on this device; firmware-internal behavior when input timing is 150 but the active table is the 144 one (FRC decimation/resampling is speculation without evidence).

### 1.4 Actual-state readback paths

**Real readback (reads the IC or measures):**

- FACT: `handleReadRegister@0x40648` (vivo.r.asm 87876–88011): RD_REGISTER ioctl, copy_from_user 8 B {addr,value}, `getDeviceRegister@0x49078` (SPI; 90 call sites module-wide) reads any IC register, copy_to_user returns it. Most general read-only probe.
- FACT: `getAsicSetting@0x3f6a4` (vivo.r.asm 86524–86734): `writeAPICmd(0x8f200000)` then `getDeviceRegister(0x9f0a0128)` reads a 32-bit status word (log format .rodata+0x19571, source line 1995). Fields: bit0 enMemcType, bits1–3 enMEMCInterpolation, bits4–6 enNR, bits8–9 enAISR, bit10 enCSITx, **bits11–14 enScenario (actual IC scenario readback)**, bits16–19 color switches, bits20–21 enSharpness, bits22–23 enCCE, bits24–25 enSDR2HDR, bits26–27 enLUT3D, bits28–29 enPCC. Warning: `enTx0Framerate`/`enMEMC` in the same log come from `.bss+0x1f08` (stored request copy), **not** readback.
- FACT: USECASE_INFO poll registers `0x9f0a00d0` (expect `0x5a21xxxx`/`0x5a01xxxx`, string `USECASE_IFNO_SYS(0x%08x)`) and `0x9f0a00d4` (`0x5a32xxxx`) — the driver itself polls these to confirm the IC entered the target usecase; readable via RD_REGISTER. INFERENCE: `0x5a21` likely encodes scenario/state; exact bit semantics UNKNOWN.
- FACT: `vis_display_regRead@0x36b98`, `getDataLog@0x36a0c` (bulk dump), `GetFrcStatus@0x3ee84`, `isFRCStatusReady@0x37108`, `getAbnormalStatus@0x3fd58`, `getPanelESDStatus@0x40258` all read status over SPI.
- FACT: `panel_get_actual_fps@0x15b7c` (vivo.r.asm 29209–29296): unless a flag (`[vivo+0x6e8]+0x18`) is set, it waits 1 then 200 vblanks (`__drm_wait_vblank`) and converts ktime delta to fps — a TE/vblank measurement. Flag set ⇒ returns stored `vivo+0x454`. Sole caller `lcm_fps_show@0x23918` (sysfs `lcm_fps`, string vivo.str 0x105ad). See §2.
- FACT: `vis_dsi_cmd_send@0x322a4` / `vis_dsi_cmd_recv@0x3314c` exist (recv call sites from 0x5e30). UNKNOWN whether recv constitutes DDIC DSI readback.

**Fake readback (stored values — do not cite):**

- FACT: `vis_get_fps@0x32b60` / `nvtchip_get_fps@0x5f5c` return the notified value. `handleReadTE@0x3eb18` (RD_TE) prints `u32TE = %d` from `vis_get_fps` — not a TE measurement. `handleReadWidth@0x3ec40` likewise stored. `getAsicSetting`'s enTx0Framerate likewise stored (above).

**Surfaces:**

- FACT: debugfs dir `novatek_debugfs` (.rodata+0x1df69), file `myblob` (.rodata+0xfce5, 0644), created by `vis_display_debugfs_init@0x2ef78` (vivo.r.asm 62812–62922). Read (@0x2f094) returns a static 32 B blob; write (@0x2f114, 9052 B) is a command parser (handleWriteCmd, handleSetLCMID, preload boot/main code, …) — a write surface, not a usecase/fps readback node. Not to be used under read-only guardrails.
- FACT: sysfs attributes (`vis_display_sys_attrs`, .rodata+0x21e08): `extic_enable`, `vis_ic_ctl`, `vsync_timeout`, `esd_status`, `esd_recovery`, `extic_ddic_ctl`, `extic_ver`, `panel_mult_res`. No usecase/fps readback (`lcm_fps` lives in the panel attribute group).
- FACT: Device node `/dev/vis_display_spidev` (so.str 0xb043); char-dev read/write (@0x396d8/@0x39728) are log-only stubs. NT72325 registers are SPI, not I2C.
- FACT: `nvtchip_get_datarate_withoutcmd52@0x5f38` is `mov w0,#1; ret`. `vis_dsi_getDataRate@0x32e24` fixed-point converts the stored datarate (exact coefficient UNKNOWN).

## 2. TE/vsync counters and timestamps — independent scanout evidence

- FACT: Existing device logs contain no TE/vsync/vblank/frame-count lines (full grep: only 5 false hits on `data_rate_notify`). set_mode→panel_switch median 0.363 ms (n=95, 0.187–0.873 ms) is driver execution time; panel_switch spacing (median 8.7 s) is operator dwell. **Stored logs carry zero scanout-rate evidence.**
- FACT: Command-mode vblank chain: `sde_encoder_phys_cmd_control_vblank_irq@0x928e4` registers irq type 7 via `sde_encoder_helper_register_irq@0x74c58` (SDE core-irq domain, not a dedicated GIC line). `sde_encoder_phys_cmd_te_rd_ptr_irq@0x98084` (1696 B) does the work (ktime timestamp, event queue); `te_assert_irq@0x98f04`/`te_deassert_irq@0x99094`/`tear_detect_irq@0x98d74` only evtlog/ftrace — no counting.
- FACT: Counting hub `sde_encoder_vblank_callback@0x84f44`: ktime (possibly grid-adjusted by `sde_encoder_event_timestamp_adjust@0x73920`) stored at `phys+0x358`; `stadd` increments `phys+0x354` and `encoder+0x30c`. `sde_crtc_vblank_cb@0x69cd4`/`sde_crtc_vblank_notify_work@0x68d10` increment `crtc+0x1158`, store first/latest ts at `crtc+0x1168`/`+0x1170`, `kernfs_notify`, `drm_crtc_handle_vblank`. This is a TE-driven counter independent of the SF mode table and of frame-rate test apps.
- FACT: DRM interfaces present: `sde_crtc_get_vblank_counter@0x6b6ec` (→`sde_encoder_get_frame_count@0x82a60`), `sde_crtc_get_vblank_timestamp@0x6b964` (→`sde_encoder_get_vblank_timestamp@0x82ad4`, reads `phys+0x358`), `sde_crtc_enable_vblank@0x6b7cc`.
- FACT: Hardware vsync registers exist (`sde_hw_intf_get_vsync_info@0x109924` regs 0x294/0x298/0x2b0/0x2b4/0x2dc; `sde_hw_intf_get_vsync_timestamp@0x109f30` regs 0x214/0x218 or 0x21c/0x220) but have no sysfs/debugfs export; reading them needs a ko kprobe — fallback only.
- FACT: vivo side also computes TE fps internally: `panel_te_irq_handler@0x1b7c0` (vivo_display.ko; format strings `actual_frametime=%llu us actual_fps=%d`, `te_duration:%lld, actual_te_fps:%lld, te_fps:%d, te_count:%d`, mismatch warning `actual fps(%dHz) is mismatch with system fps(%dHz)`); `panel_vblank_irq_handler@0x1161c`, `panel_skip_vblank_report@0x1c374`. INFERENCE: default log level may suppress these.

**Ready-made read-only measurement surfaces (recommended order):**

1. FACT: `lcm_fps` sysfs — `lcm_fps_show@0x23918` → `panel_get_actual_fps@0x15b7c`: wait 1 vblank, ktime, wait 200 vblanks, ktime; output `software fps=%dHZ,hardware fps=%d.%d%d%dHZ,te fps=%dHz` (variant without te segment exists). `__drm_wait_vblank@0x8ec8` waits on the DRM vblank counter (§2 chain), not the mode table. Pitfall (FACT): flag `[vivo+0x6e8]+0x18` set ⇒ returns stored `vivo+0x454` unmeasured; validate with 120/144 controls (§6). UNKNOWN: exact sysfs path (find on device).
2. FACT: `measured_fps_show@0x7326c` (ktime-delta fps, `Measured FPS for crtc%d is %d.%d`) and `vsync_event_show@0x7316c` (`VSYNC=%llu` = `crtc+0x1170` ns, pollable). INFERENCE pitfall: `phys+0x358` may be grid-adjusted by nominal fps in `sde_encoder_event_timestamp_adjust@0x73920` (udiv/umulh by fps) — timestamp deltas may be contaminated by the requested tier; counter deltas are not. Use counts as primary evidence.
3. FACT: debugfs `_sde_debugfs_status_show@0x6c538` (`vblank fps:%lld count:%u total:%llums total_framecount:%llu`, read clears count/first-ts) and `_sde_debugfs_fps_status_show@0x6cd14` (≥1 s window, read clears). `sde_debugfs_core_irq_show@0x9ac14` shows only idx/irq/enable/cb — no event counts, useless for rate. UNKNOWN: why `debugfs dri/0` was absent earlier; sysfs route unaffected.
4. FACT: `/proc/interrupts` SDE aggregate line (handler `msm_irq@0x19ac2c` → `sde_core_irq_callback_handler@0x9a9ec`) sums all SDE internal irqs — polluted by ctl_done/pp_tx_done; usable only as same-window corroboration. FACT: `TE_GPIO` (`dsi_display_register_te_irq@0x15f1dc`, handler @0x15f318) is `disable_irq`'d immediately after registration and only enabled during ESD status check (`dsi_display_status_check_te@0x160314`) — its counter normally does not move; a static count does not mean no TE signal.
5. FACT: `refresh_monitor_show@0x24c0c` → `ddic_refresh_calibration_avg_refresh(_v2)@0x2285c/0x22a18` (avg_refresh/last_ts/fps_table statics). INFERENCE: TE-derived DDIC refresh average, good cross-check for `lcm_fps`; exact window/software contamination UNKNOWN.

**Decision thresholds (for §6 protocol):** true 144 ⇒ lcm_fps hardware 143.5–145.0, 200-vblank ≈1389 ms, TE period 6.944 ms, 10 s count Δ≈1440. True 150 ⇒ 149.0–150.5, ≈1333 ms, 6.667 ms, Δ≈1500. Boundary 147 Hz / Δ1470. The 56 ms / 277 µs / 60-count separations dwarf ktime jitter and ±2 count error.

## 3. RM69390 dvt1 vs dvt3 — complete comparison

Full evidence: `evidence-dvt1-dvt3.md` (219 lines, this repository). Summary:

- FACT: All three dtb entries carry byte-identical dvt1 and dvt3 subtrees respectively; entry24 used as canonical. `panel24.txt` is the base node, background only.
- FACT: Host-side zero difference: the 6 common WQHD timings share clockrate (1201/1532 MHz), framerate, porches (h 45/60/8, v 8/8/8), phy-timings and DSC (720×22) byte-for-byte. Scalar differences only: dvt3-only `te-width-us` (156/131), roi-alignment, partial-update; dvt1 1pulse tier lacks phy/topology/xfer. No same-name-different-value anywhere.
- FACT: higher `fe40;75f2;fe00`, normal `75fb`, ASIC wqhd120 `52ff3c8c` / wqhd144 `52ff34d0` (non-wqhd 120 also `34d0`), off/AOD-on byte-identical; 8a (10/11/13/15), cb, 49 tier values identical.
- FACT: Init differs most: dvt1 358–360 commands (~3.35 KB) vs dvt3 821–823 (~11 KB); first 116 payloads identical; dvt3 adds whole pages fe82 (186 cmds), fe5a (71), fe85 (34) and 22 extra 129 B long tables (INFERENCE: gamma/calibration-like; semantics UNKNOWN). At the frame-rate slot dvt1 has `fe98;c60cd4;cb01;fe00;8a10`, dvt3 `fe98;cb01;fe00;bc01;8a10`.
- FACT: timing-switch: dvt1 11–13 commands (fe4a prefix `6202;8702;a302;c902` + c6 triple + trailing `0200`, no bc); dvt3 5–7 (bc01/bc02 adjacent to 8a, no fe4a prefix/c6/0200). Per-tier sequences tabulated in the evidence file.
- FACT: res-switch payloads exist **only in dvt3** (20–22 commands: fe44 group 71/4x/78/79 + `0200;f1a3` + zero-clear group + `fbaa(wait)`); dvt1 has only the res-switch-state property, no payload. UNKNOWN: dvt1's actual tier-switch path in the driver.
- FACT: Node inventory: dvt1 has 4 FHD stub nodes (phy/topology only); dvt3 has full fhd_120_tc/144_tc (1080×2376, 825/964 MHz). Root nodes 91 vs 97 properties, 82 identical; differences include lcmid-sequence (dvt3 contains 0x30→0x82, consistent with active=dvt3), brightness cap (8012 vs 7707), higher-fps-support/partial-update/dbi-error dvt3-only, lp11-init/boostbypass dvt1-only. Power subnodes differ in one power_off delay (3000 vs 5000 µs).
- INFERENCE: dvt3 is a later calibration revision of the same panel; the frame-rate skeleton is identical across revisions. The fe4a prefix quad and c6 triple are known-value slots the dvt3 switch path never writes — an unexcluded difference axis, not evidence they gate 150.
- UNKNOWN: fe4a/c6/bc/0200/f1a3/fbaa register semantics; whether dvt3's extra tables contain frame-rate slots; dvt1 res-switch driver path.

## 4. 144 vs 150 — DSI clock, PHY timing, panel timing

- FACT: Clockrate is per-lane bit rate (`dsi_ctrl_update_host_config@0x155ba8` log string .rodata+0x672b `bit_clk_rate=%llu, bit_clk_rate_per_lane=%llu`, per-lane = host_cfg+0x88). 144: 1532 Mbps/lane, UI 0.653 ns, byte_clk 191.5 MHz. 150 target: 1595.833 Mbps/lane (+4.167%), UI 0.627 ns, byte_clk 199.48 MHz. 120: 1201 Mbps. esc_clk fixed 19.2 MHz (host_cfg+0x78 written as 0x124f800 in `dsi_panel_get_host_cfg_for_mode@0x17c678`). Driver pclk = bit_clk×lanes/bpp (bpp table .rodata+0x74a74, host_cfg+0x4 enum 7→30): 204.27 MHz @144, 212.78 @150 (nominal 30 bpp clock-tree value, not DSC throughput).
- FACT: Porches identical all tiers; total pixels (1440+45+60+8)×(3168+24) = 1553×3192 = 4,957,176 (+8.66% over active). Equivalent pixel clock 713.8 MHz @144, 743.6 @150. Required lane rate at DSC 8 bpp (total-pixel basis): 1427.7 Mbps @144 (actual 1532, +7.31% margin), 1487.2 @150 (target 1595.8, same +7.31%). 120 margin is only +0.95% (1189.7 vs 1201). INFERENCE: cloned-150 link budget is exactly as tight as 144, no tighter; porch changes already tested negative (v17 var9, v26 full combination).
- FACT: DSC identical all tiers: 8 bpp, 10 bpc, slice 720×22, slice-per-pkt 1, block prediction on, topology [2,2,1], panel bpp 30. 288 slices/frame, 15840 B/slice, payload 36.495 Mbit/frame. `qcom,mdss-mdp-transfer-time-us=7400` present on 60/90/120 nodes, **absent on 144** (all entries). Payload transfer (excl. overhead): 120: 7.597 ms / 8.333 ms period (91.2%); 144: 5.956/6.944 (85.8%); 150: 5.717/6.667 (85.8%), margin 0.949 ms. INFERENCE: packet/HS overhead ≈0.02 ms, negligible vs margin; 120 payload already exceeds the DT 7.4 ms figure, so that property is an MDP scheduling budget, not a hard cap.
- FACT: PHY timings are 14-byte arrays: 60/90/120 `[0,40,10,11,27,26,10,11,10,2,4,0,33,15]`, 144 `[0,53,13,13,31,28,13,13,12,2,4,0,42,18]`; FHD scales monotonically with clk. Parse path `dsi_panel_get_mode@0x179854` (0x17b910): bytes expanded to u32 array at priv+0x14d0, length priv+0x14d8=14 (matches log phy args=14/1). `dsi_phy_hw_timing_val_v4_0/v5_0/v7_2` require len 14 (v3_0 takes 12), store to timing_params+0x34..0x41. UNKNOWN: actual PHY HW version.
- FACT: 120→144 count ratios 1.08–1.33 vs clk ratio 1.276 — roughly clk-scaled with rounding/floors (idx9/10 constant 2/4, idx0/11 constant 0). INFERENCE: counts are UI-denominated, DT values keep absolute durations ~constant across tiers (e.g. 53×0.653=34.6 ns @144 vs 40×0.833=33.3 ns @120); per-index name mapping (clk_prepare/zero/pre/post/trail, hs_prepare/zero/trail/rqst/exit, ta_go/sure/get per `dsi_phy_hw_calculate_timing_params@0x145dd4` log strings) is plausible but **UNKNOWN** per-index, especially idx0=0/idx11=0.
- FACT: At requested-150 the cloned mode reuses the 144 priv, so the 144 PHY counts are issued unchanged while clk rises 4.167% ⇒ absolute PHY transition durations shrink ~4.0% (UI interpretation). Extrapolated 150 counts would be ≈[0,55,14,14,32,29,14,14,13,2,4,0,44,19] (×150/144, INFERENCE). INFERENCE: 4% shrink is normally inside D-PHY min/max windows, and PHY/SI violations would show as artifacts/link errors, not a clean 144.9 lock — PHY counts are unlikely to be the lock, but panel-side hs_prepare/clk_zero floor sensitivity is UNKNOWN without error counters.
- FACT: host_cfg (display+0x360) fields from `dsi_panel_get_host_cfg_for_mode@0x17c678`: +0x00 op_mode (panel+0x550); +0x04..+0x5b lane/color/traffic block (+0x4 color enum→bpp, +0x8 lane mask popcount→lane count at +0xc, +0x38 PHY-type flag); +0x60..+0x7f timing block (+0x78 esc 19.2 MHz, +0x80 byte_clk×8 backfilled); **+0x88 bit_clk_rate** (panel+0x580≠0 ? mode+0x30 : priv+0x1500; this device +0x580=0, hence early 150 attempts silently ran 1532 MHz); +0x90..+0x14f mode copy 192 B (+0xbc refresh); +0xd0 priv+0x14e8 (UNKNOWN, qsync/min-fps-like); +0xd8/+0xd9 dsc flags; +0xe0 DSC ptr priv+0x1558; +0xe8 second DSC ptr priv+0x1630; +0x120 panel+0x7c8 flag (extra link-freq update when set, semantics UNKNOWN).
- FACT: `dsi_ctrl_update_host_config@0x155ba8`: flags&0x31==0 computes lanes/bpp/bit_clk_total/pclk/byte_clk, caches ctrl+0x590..+0x59c, calls `dsi_clk_set_link_frequencies@0x1803d4`; flags with 0x31 memcpy host_cfg (344 B) to ctrl+0x5d0 only. host+0x88==0 fallback recomputes from refresh/porch/DSC bpp capped by priv+0x1508 — not taken at 150 (patched non-zero, readback 1595833333 observed in logs).
- FACT: `dsi_phy_set_timing_params@0x13dac0`: validates, locks phy+0x20, calls phy+0xc8 timing_val (kCFI 0x11389b63) into phy+0x218, sets phy+0x260 cached flag, commits via phy+0xf8 when requested. set_mode call sites 0x169b2c/0x169b70 (dynamic-refresh, commit=w27) and 0x169de0/0x169e24 (commit=0). The compute-from-clk path `dsi_phy_update_phy_timings@0x13d61c` is **not** taken on regular tier switch — the driver never recomputes PHY counts for the raised clock.
- UNKNOWN: PLL actual lock frequency and panel-side reception margin at 1595.8 Mbps (host_cfg readback proves programming intent only); PHY count names/units; host_cfg+0xd0/+0x120, priv+0x14e8 semantics; driver default when transfer-time absent.

## 5. Evidence table (new/changed claims only; Task 001 table stands otherwise)

| Claim | Status | Artifact | Symbol / offset | Notes |
|---|---|---|---|---|
| TX_FR enum 24/30/60/90/120/144/MAX=12 | FACT | visdisplaysrv so | tx_fr_debug .data+0x44418 | No 150 |
| Scenario enum, 1=DISPLAY1 | FACT | visdisplaysrv so | usecase_debug .data+0x44008 | Corrects Task 001 |
| get_usecase_id returns enScenario | FACT | vivo_display.ko | @0x38544/@0x38554, vivo.r.asm 76438+ | Gate unrelated to fps |
| fps notify stores 150 verbatim | FACT | vivo_display.ko | vis_fps_notify@0x32aa4, vivo.r.asm 68257+ | No clamp |
| fps-match check aborts setUseCase | FACT | vivo_display.ko | setIoctlUseCase@0x3bcd0, check 0x3c470, fail 0x3c714 | Returns 0xdeadfffc, no table sent |
| Skip conditions (3) runtime state | UNKNOWN | — | gbEnableSkipFpsCheck etc. | dmesg-decidable |
| No 150 branch in scheduler | FACT | vivo_display.ko | prepareUsecaseSetting inlined, vivo.r.asm 81653+ | ~40 branches enumerated |
| DISPLAY1 1440×3168 RX1532M/TX1352M | FACT | vivo_display.ko | 0x3c8bc, vivo.r.asm 82618+ | Source line 618 |
| SPI arbitrary register read | FACT | vivo_display.ko | handleReadRegister@0x40648, getDeviceRegister@0x49078 | vivo.r.asm 87876+ |
| enScenario readback bits11–14 | FACT | vivo_display.ko | getAsicSetting@0x3f6a4, reg 0x9f0a0128 | enTx0Framerate is stored, not readback |
| USECASE_INFO poll regs | FACT | vivo_display.ko | 0x9f0a00d0/0x9f0a00d4 | Bit semantics UNKNOWN |
| RD_TE/vis_get_fps are stored values | FACT | vivo_display.ko | handleReadTE@0x3eb18, vis_get_fps@0x32b60 | Fake readback |
| lcm_fps measures 200 vblanks | FACT | vivo_display.ko | lcm_fps_show@0x23918, panel_get_actual_fps@0x15b7c | Flag fallback to stored value |
| Logs have no TE counters | FACT | vivo-oc*.txt | — | set_mode→switch median 0.363 ms |
| Vblank counting hub | FACT | msm_drm.ko | sde_encoder_vblank_callback@0x84f44, crtc+0x1158 | TE-driven, SF-independent |
| TE_GPIO normally disabled | FACT | msm_drm.ko | dsi_display_register_te_irq@0x15f1dc | Counter static ≠ no TE |
| dvt1/dvt3 host timings identical | FACT | dtbo entry24–26 | evidence-dvt1-dvt3.md | Init/switch sequences differ |
| res-switch payload dvt3-only | FACT | dtbo entry24–26 | evidence-dvt1-dvt3.md | dvt1 path UNKNOWN |
| Lane rate = clockrate; margins equal | FACT | msm_drm.ko + dtbo | dsi_ctrl_update_host_config@0x155ba8 | 85.8% occupancy both tiers |
| PHY counts stay at 144 values @150 | FACT | msm_drm.ko | dsi_phy_set_timing_params@0x13dac0 | No clk-based recompute on switch |
| PHY count names/units | UNKNOWN | — | priv+0x14d0 array | UI interpretation is INFERENCE |
| PLL lock / SI margin @1595.8 | UNKNOWN | — | — | Intent readback only |
| IC internal state at 150 request | UNKNOWN | — | — | Readback paths now identified, not yet exercised |

## 6. Smallest useful next read-only steps (in order)

1. **dmesg grep after requesting 150** (no writes): look for `TX0 FPS does not match the panel fps` / `panel fps = 150`. Presence proves the §1.2 abort fires at runtime; absence plus a later successful WR_USECASE log proves a skip condition holds. Either outcome collapses the main uncertainty.
2. **lcm_fps three-tier control**: find node (`find /sys -name lcm_fps -o -name measured_fps -o -name vsync_event -o -name refresh_monitor`), keep screen animated at fixed brightness, read 3× per tier in order 120 → 144 → requested-150 → 144, plus 10 s `/proc/interrupts` SDE-line delta per tier. Controls validate the measurement surface (120 must read ≈120; a reading exactly equal to the request, e.g. 150.000, indicates the stored-value fallback and voids step 2's primary). Thresholds in §2. This upgrades "144.9 system reading" to TE-count evidence either way.
3. **NT72325 state readback while requesting 150** (read-only ioctls/sysfs only, reviewed beforehand): enScenario bits via getAsicSetting path and USECASE_INFO `0x9f0a00d0` via RD_REGISTER, compared against the 144 baseline. Distinguishes "table never updated" from "table updated, scanout still 144".
4. Downshift subgroup isolation already prepared (timing-only / fe44-only / normal+ASIC) with lcm_fps as the readout instead of the system frame-rate reading.
5. Obtain ASICScene.xml contents read-only to confirm so-side enFrameRateTx0 values per scene.

## 7. Limitations

- No driver/HAL source; all code claims rest on disassembly of stock binaries and dtbo extraction held outside this repository (except `evidence-dvt1-dvt3.md`).
- Runtime states (skip conditions, HAL ioctl timing, lcm_fps flag/path, debugfs availability) are unmeasured; §6 steps require device-side read-only commands by the owner.
- NT72325 firmware internals and RM69390 register semantics remain undocumented publicly; fe4a/c6/bc/0200/f1a3/fbaa and USECASE_INFO bit meanings are UNKNOWN.
- v27 whole-res-switch 150 extrapolation (variants 45/46) and downshift subgroups (33/35/37) were still untested at report time; no result assumed.

## 8. Provenance

Artifacts: `msm_drm.ko` 5584904 B BuildID sha1 `b40b6d67f2d52a8843844c862f14bfe29bc47ce9`; `vivo_display.ko` 1376888 B BuildID sha1 `493b5457be11c86f8809ef5c42703c714b38133c`; `vendor.novatek.hardware.visdisplaysrv_1.0-impl.so` 306 KB stripped, BuildID md5 `bcf4463a3ce3ef4adafb571c4b6bad11`; dtbo entries 24–26 of 44. Tools: llvm-objdump-23 (-dr), llvm-nm-23, llvm-readelf-23, strings, c++filt. Historical device observations rest on the project log and dmesg captures cited in Task 001. Nothing here was obtained by flashing, partition modification, hardware register writes, or unreviewed device operations.

## 9. External review disposition (DeepSeek v4-pro)

- FACT: This report was reviewed by DeepSeek v4-pro (balance 2.79 CNY before and after, deduction lag possible; owner notified via QQ). Adopted: §0/§1.2 abort chain is a static code path, runtime firing is INFERENCE/UNKNOWN until dmesg/readback (§6 step 1/3); "consistent with 144.9" is not causal support; §2 thresholds are a proposed decision rule (INFERENCE), not a validated fact, and 144.9 sits near the boundary so controls matter; PHY symptom expectation (artifacts vs clean lock) is a hypothesis, not an exclusion; §0 ranking is a prioritized hypothesis list, not a proven conclusion; other table-update/bypass paths and DDIC OSC deviation as the source of the exact 144.9 value remain unexcluded.
- Not adopted as downgrade: "fake readback" for `vis_get_fps`/RD_TE/enTx0Framerate rests on direct disassembly showing stored-value returns, so it stays FACT about the code path (it says nothing about hardware state, which is exactly the point).

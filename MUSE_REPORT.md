# Muse Research Report

**Task:** V2408A / RM69390 refresh-rate path investigation (Research Task 001)
**Status:** Completed — read-only source/binary inspection
**Method:** Read-only inspection of this repository, a locally extracted dtbo panel dump, and disassembly of the stock `msm_drm.ko` / `vivo_display.ko` modules copied read-only from the device. No hardware writes, flashing, or partition changes were performed for this report.

> Evidence labels: **FACT** = directly observed in cited source/binary/device log; **INFERENCE** = reasoned from cited evidence; **UNKNOWN** = not established by available evidence.
> Line numbers below refer to the local research artifacts named in each row (dtbo dump `panel24.txt`, disassembly `*.asm`, project log `ANALYSIS.md`), not to files in this repository, because this repository contains no driver source (see §8).

## 1. Executive summary

- FACT: This repository contains only documentation (`PROJECT_CONTEXT.md`, `GPT6_TASK.md`, this report, connectivity tests). No kernel, HAL, or panel source is present, so every code-level claim below rests on binary disassembly and dtbo extraction held outside the repository, cited by artifact and line.
- FACT: The framework/driver layers accept a 150 Hz mode (SurfaceFlinger enumerates it after HWC restart; `dsi_display_set_mode` runs with refresh=150; DSI host clock is programmed to 1595833333 Hz; nvtchip notifications carry arg=150). System-side frame-rate readings nevertheless stay near 144 Hz (physical scanout not independently measured, §3).
- FACT: No explicit `min(fps, 144)` clamp was found in `vivo_display.ko` or `msm_drm.ko`. No cap has been proven to exist; if one does, it is not a simple numeric clamp in those two modules.
- FACT: The NT72325 (nvtchip) userspace usecase enumeration tops out at 144 (24/30/60/90/120/144/MAX); there is no 150 entry. A 150 request therefore has no matching usecase.
- INFERENCE: The strongest remaining suspects are (a) NT72325 usecase fallback to the 144 configuration, and (b) RM69390 DDIC-internal timing/oscillator configuration that the extrapolated register values do not move. Neither is proven; the NT72325 internal state has no demonstrated readback.
- FACT: A known-good 120 Hz res-switch register group, sent while the system stayed at 144 Hz, pulled scanout down to ~120 Hz. The DDIC register groups do control scanout downward; the upward direction is what fails.
- UNKNOWN: Whether the panel physically scans at exactly ~144.9 Hz. That number is a system-side frame-rate reading, not a TE or optical measurement.

## 2. NT72325 / nvtchip usecase call chain

Call order inside `dsi_panel_switch` (msm_drm.ko, disassembly `dsi_panel_switch.asm`):

1. FACT: `vivo_panel_handle_pre_timing_switch` is called first (asm line 67). It walks a list at `priv+0x1918` built from the DT property `vivo,dsi-pre-timing-switch-from`; that property is absent in all three dtbo entries that contain pd2408 panels (entries 24–26 of 44), so the list is empty and this ASIC path never sends (ANALYSIS.md, v10/v11 entries).
2. FACT: `is_nvtchip_supported` then `nvtchip_notify_fps_by_mipicmd(panel)` (asm lines 73–78). This is the actual ASIC sender: it reads `cur_refresh` from `cur_mode+0x2c`, and is gated by `nvtchip_get_usecase_id() == 1`; otherwise it only records `pre_refresh_rate` and returns. With the gate open, `cur == 144` sends cmd_set type 187 (ASIC 144 payload `52 ff 34 d0`); `cur != 144` with `pre >= 121` sends type 186 (ASIC 120 payload `52 ff 3c 8c`); `pre < 121` skips. There is no branch for 150 as a distinct value — 150 falls into the `cur != 144` arm.
3. FACT: timing-switch (type 21) or res-switch (type 9) is sent via `dsi_panel_tx_cmd_set` (asm lines 209, 283, 378). On this panel variant (`vivo+0x448 == vivo+0x44c`, both 1440) the type 21 timing-switch path is taken; type 9 was never observed in logs.
4. FACT: `panel_set_osc(vivo, 0)` (asm line 307) — the argument is a boolean on/off, stored at `struct+0x3e8` in `vis_dsi_set_panel_osc`; it is not an oscillator frequency value. All stock call sites pass 0.
5. FACT: `nvtchip_fps_notify([vivo+0x484])` (asm line 314) forwards to `vis_fps_notify`, which only stores the value into `gpstVisDsiStatus[0]`; no clamp or usecase mapping in that function.
6. FACT: In `dsi_display_set_mode`, `nvtchip_fps_init`, `nvtchip_data_rate_notify`, `nvtchip_lcm_id_notify`, and `nvtchip_handle_pass_through` are called (asm lines 821–834), each behind `is_nvtchip_supported`.
7. FACT: Userspace side (`vendor.novatek.hardware.visdisplaysrv`): `EN_USECASE_TX_FR` enumerates only 24/30/60/90/120/144/MAX. `vis_dsi_isPanelFpsMatch` maps enum 2/3/4/5 → 60/90/120/144 (plus 360). `prepareUsecaseSetting` contains multiple hardcoded `1440x3168 FPS=144` branches. No `cmp #144` hard clamp was found; 150 is simply an unknown enum value.
8. FACT: Forcing the kernel-side usecase getter to return 1 and `vivo+0x484` to 150 (variant 29) made type 186 actually transmit with the extrapolated ASIC payload, and scanout still stayed ~144 Hz. That excludes the kernel gate as the sole limiter, not the NT72325 internal state, which was never read back.
9. UNKNOWN: What usecase the NT72325 firmware actually enters when notified of 150, and whether it sits in the scanout path at all (it may be a MEMC/super-resolution bypass). No register readback path for it has been demonstrated.

## 3. Origin and meaning of the approximately 144.9 Hz value

- FACT: The ~144.9 Hz figure (peak 145.0, mean 144.4 in the same capture) comes from a system-side frame-rate measurement shown while Settings reported a selected 150 Hz mode. It is not a TE-pin measurement, not an optical/photodiode measurement, and not a DDIC register readback.
- FACT: Framework state at the same time said 150: SurfaceFlinger enumerated a 150.00002 Hz mode (vsync period ≈ 6.6667 ms), `mUserPreferredMode` fps=150, Settings maximum 150 Hz. So framework-reported mode and the frame-rate reading disagree. INFERENCE: the reading tracks the panel side while the mode table tracks the request.
- INFERENCE: A system-side frame-rate counter in command mode ultimately paces off TE/vsync events returned from the DDIC, so a stable ~144.9 reading is consistent with DDIC scanout remaining at its 144 Hz timing while the SoC believes it requested 150. This is consistent with, but does not prove, physical 144 Hz scanout.
- UNKNOWN: The exact counter source of the reading (which app/service, what window, whether LTPO idle-down was fully excluded). Fixed brightness and consistent method were used, but the measurement chain is not documented to metrology standard.
- FACT (negative): Write-success logs do not prove acceptance. Multiple variants show payloads transmitted byte-for-byte (tx logs) with no scanout change; conversely the 120 Hz res-switch group changed scanout, proving at least that group is applied by the DDIC.

## 4. RM69390 initialization and refresh-rate tables

- FACT: Active panel is the dvt3 variant: bootargs `msm_drm.dsi_display0=qcom,mdss_dsi_pd2408_boe_rm69390_144hz_wqhd_plus_dsc_cmd_dvt3`, `lcm_software_id=0x82`. Of 8 rm69390 nodes in dtbo, only pd2408 dvt1/dvt3 carry full WQHD timings; the rest have a single 120 Hz placeholder timing.
- FACT: dvt3 timings (1440×3168, DSC command mode): 60/90/120 Hz share DSI clock 1201 MHz; 144 Hz uses 1532 MHz. Porches are identical across tiers (h 45/60/8, v 8/8/8 in mode struct fields). There is no 150 Hz timing node; INFERENCE: a 150 mode can only be a cloned 144 mode sharing the 144 `priv` (command sets), which is what was tested.
- FACT: Mode selection: `dsi_display_get_modes` builds the mode array once from DT timings and caches it at `display+0x320`; `dsi_connector_get_modes` converts to DRM modes; `dsi_display_find_mode` matches the requested mode; `dsi_display_set_mode` copies the mode into `panel+0x5a0` and `dsi_panel_switch` sends the command sets from that mode's `priv`. Command-set selection is therefore by mode's `priv` pointer, not by refresh value — a cloned 150 mode sends the 144 sequences unless payloads are patched.
- FACT: timing-switch (type 21) sequences, dvt3: 144 Hz = `fe98 cb01 fe00 bc01 8a10`; 120 Hz adds `fe44 97 7c3e` and `8a11`; 90 Hz = `bc02 … 8a13`; 60 Hz = `cb02`, `97 7c3e`, `8a15`. The `8a` divider is the last command: 60=0x15, 90=0x13, 120=0x11, 144=0x10. Changing only `8a` 0x10→0x0f locked scanout at 90 Hz (excluded as a sole lever; also poisons combinations).
- FACT: `cb` is a color register: `cb00` turned the screen green (recovered by reboot). It must not be treated as a frame-rate lever.
- FACT: res-switch (type 9) carries fe44-page frame-timing registers that vary with fps: 144 Hz blocks `fe44 7180 4d3f 7800 7900 fe00` and `fe44 7100 4d00 7809 79cf fe00 8a10 fbaa(wait15)`; 120 Hz `71 10 / 4e df`; 90 Hz `71 01 / 50 67`; 60 Hz `52 ef`. Conservative (71c0/4d3c) and aggressive (71dc/4cd7) 150 extrapolations, in both orders and with/without the second zero block and commit values `7809/79cf`, all transmitted and none moved scanout.
- FACT: ASIC WQHD payloads exist only for 120 (`52 ff 3c 8c`) and 144 (`52 ff 34 d0`) — two points, no third. Both linear (0x32e1) and period-model (0x3344) 150 extrapolations transmitted (once the nvtchip gate was forced) with no effect.
- FACT: higher-fps (type 130) is `fe40 75 f2 fe00`, normal (type 132) `75 fb`, identical across tiers; no direct send site for type 130/132 exists in msm_drm. Injecting the full higher triple into timing-switch transmitted and did not unlock.
- FACT: Init (type 1, on-command) is ~821 commands; the four tiers' init sequences differ only in the cb/bc/8a/49 tail. No fps-varying oscillator page was found in init. `panel24.txt` line 85 shows the on-command blob; line 84 the PHY timings; line 86 the timing-switch command (base node; dvt3 values above are from the dvt3 node extraction in ANALYSIS.md).
- UNKNOWN: DDIC-internal oscillator trim / OTP fuse state. RM69390 has no public datasheet or register documentation found; a same-vendor 144→165 Hz precedent on a different DDIC (RM692H5) locked in an internal OSC page, but values do not transfer across DDICs.

## 5. DSI host timing and lane PHY constraints

- FACT: The dynamic-clock path (`dsi_display_dynamic_clk_configure_cmd`) does not run on this device: it requires mode flag bit5 plus `panel+0x550 == 2`; observed flags keep it off, and instrumentation saw no call.
- FACT: The real clock path is `dsi_panel_get_host_cfg_for_mode` (set_mode asm line 227) filling `host_cfg`, then `dsi_ctrl_update_host_config` programming hardware. With `panel+0x580 == 0`, `host_cfg+0x88` takes `priv+0x1500` (1532000000) and ignores the mode's clk field — which is why early 150 attempts silently ran the 144 clock. Patching `host_cfg+0x88` to 1595833333 at `dsi_ctrl_update_host_config` entry was observed in the return-path readback, and scanout still stayed ~144 Hz. INFERENCE: DSI clock is therefore excluded as the sole lock.
- FACT: `dsi_phy_set_timing_params` is called from set_mode (asm lines 720, 743, 940, 963); PHY timing parameters come from DT (`qcom,mdss-dsi-panel-phy-timings`, panel24.txt line 84). No 150 Hz PHY timing set exists in DT.
- FACT: `fps_switch_timing_table` lookup for an unknown fps defaults to 75 ms; the driver has no 150 Hz switch-timing entry.
- INFERENCE: 1596 MHz is +4.2% over the 144 Hz clock; lane rate headroom is plausible but unproven. Command mode writes whole frames to GRAM, so DSI throughput bounds frame delivery, not DDIC scanout; even a perfect link cannot raise scanout if DDIC timing stays at 144.
- UNKNOWN: Actual PHY lane rate achieved and panel-side reception margin at 1596 MHz; host_cfg programming and readback show intent, not signal integrity.

## 6. Evidence table

| Claim | Status | Source path | Symbol | Line(s) | Notes |
|---|---|---|---|---|---|
| Repository has no driver source | FACT | repo root listing | — | — | Only 3 docs + 2 connectivity tests |
| dsi_panel_switch call order | FACT | dsi_panel_switch.asm | dsi_panel_switch | 67, 73–78, 209, 307, 314 | pre_timing → mipicmd → type21 → osc → fps_notify |
| ASIC send gated by usecase==1 | FACT | msm_drm.ko disasm (ANALYSIS.md) | nvtchip_notify_fps_by_mipicmd @0x190600 | — | cur==144→type187; cur!=144,pre>=121→type186 |
| pre_timing ASIC list empty | FACT | dtbo entries 24–26; ANALYSIS.md | vivo_panel_handle_pre_timing_switch | — | DT property absent in all entries |
| vis_fps_notify only stores value | FACT | vivo_display.ko disasm (ANALYSIS.md) | nvtchip_fps_notify / vis_fps_notify | — | No clamp in this function |
| NT72325 enum tops at 144 | FACT | visdisplaysrv impl strings/disasm (ANALYSIS.md) | EN_USECASE_TX_FR, vis_dsi_isPanelFpsMatch | — | 24/30/60/90/120/144/MAX; no 150 |
| No min(fps,144) in vivo_display/msm_drm | FACT | full-module immediate scan (ANALYSIS.md, 2026-12-29) | — | — | 19 hits in vivo_display, none a clamp |
| 144.9 Hz is system-side reading | FACT | device capture (ANALYSIS.md v3 entry) | — | — | Not TE/optical/DDIC readback |
| SF enumerates 150, active request 150 | FACT | dumpsys display (ANALYSIS.md v20/v21) | — | — | vsync 150.00002, period ≈6.6667 ms |
| Active panel dvt3, lcm id 0x82 | FACT | bootargs (ANALYSIS.md) | — | — | Only dvt1/dvt3 have full timings |
| Tier clocks 1201/1532 MHz, no 150 node | FACT | dtbo extraction (ANALYSIS.md) | display-timings | panel24.txt:79–86 (base node) | 150 = cloned 144 priv |
| 8a divider values per tier | FACT | dtbo extraction (ANALYSIS.md) | timing-switch type 21 | — | 15/13/11/10; 0f alone locks 90 |
| cb is color, cb00 → green | FACT | device test (ANALYSIS.md v17) | timing-switch | — | Do not modify |
| fe44 extrapolations transmitted, no effect | FACT | device logs v20–v26 (ANALYSIS.md) | res-switch type 9 payloads | — | Both orders, commit kept |
| ASIC extrapolations transmitted, no effect | FACT | device logs v12, v24, v26 | type 186/187 | — | Two stock points only |
| higher triple transmitted, no effect | FACT | device logs v24/v26 | type 130 payload in type 21 | — | fe40 75f2 fe00 |
| Full combination (42/43) no effect | FACT | device log v26 (ANALYSIS.md) | count20 tx | — | All gates open, still ~144 |
| 120 res-switch group accompanied by scanout reading ~120 | INFERENCE | device log v25 (ANALYSIS.md) | var31 | — | DDIC groups control scanout downward |
| host_cfg clock programmed 1595833333 | FACT | device log v14/v25/v26 | dsi_ctrl_update_host_config | set_mode asm:227 | Readback on return path |
| Dynamic clk path inactive | FACT | instrumentation v13 (ANALYSIS.md) | dsi_display_dynamic_clk_configure_cmd | — | Flag bit5 not set |
| NT72325 internal state at 150 | UNKNOWN | — | — | — | No readback demonstrated |
| Physical scanout exactly 144.9 Hz | UNKNOWN | — | — | — | Needs TE/optical measurement |
| DDIC OSC/OTP limit | UNKNOWN | — | — | — | No RM69390 documentation |
| PHY margin at 1596 MHz | UNKNOWN | — | dsi_phy_set_timing_params | set_mode asm:720,743 | Intent shown, SI not measured |

## 7. Search log

| Search term | Location searched | Result |
|---|---|---|
| PROJECT_CONTEXT / GPT6_TASK / MUSE_REPORT | this repository (GitHub connector) | Read; no source files in repo |
| rm69390, pd2408 | vivo_display.ko strings | Absent; panel-name match is in msm_drm (`vivo_panel_ddic_match`, strcmp on priv+0x30) |
| cmp/mov #144 (0x90) | vivo_display.ko full disassembly | 19 sites / 15 functions; none a fps clamp |
| #144 immediates | msm_drm.ko full disassembly | 125 sites, mostly register offsets; fps-relevant only mipicmd cur==144 |
| nvtchip, usecase, EN_USECASE | msm_drm.ko, vivo_display.ko, visdisplaysrv impl | Call chain §2; enum caps at 144 |
| timing-switch, res-switch, asic, higher | dtbo entries 24–26 extraction | §4 tables; no 150 tier anywhere |
| OSC, osc | dtbo init sequences, vivo_display.ko | Boolean switch only; no fps-varying OSC page in init |
| dynamic_clk, host_cfg, phy | dsi_display_set_mode.asm | §5; dynamic path inactive, host_cfg is real path |
| RM69390 datasheet/register map | public web (prior sessions) | Nothing public found |
| 144 clamp in libdisplayconfig | libdisplayconfig.qti.so | Pass-through HIDL client; no 144 constant |

## 8. Missing evidence

- No driver/HAL source in this repository or publicly for this device; all code claims rest on disassembly of two stock modules and dtbo extraction. Symbol offsets are given where known; original line numbers do not exist for binary evidence.
- NT72325 firmware behavior and internal usecase state: no source, no demonstrated register readback, unknown whether it is in the scanout path.
- RM69390 register documentation: none public; fe44/ASIC/OSC semantics are inferred from tier deltas only.
- Independent physical refresh measurement (TE period or optical): absent; the 144.9 Hz value is a system-side reading.
- PHY signal-integrity margin at 1596 MHz: unmeasured.
- v27 whole-res-switch 150 extrapolation (variants 45/46) and downshift subgroup isolation (33/35/37) were prepared but not yet device-tested at report time; results must not be assumed.

## 9. Recommended next read-only steps

1. TE-rate measurement from existing kernel counters (interrupt counts / vsync timestamps) at 144 vs requested-150, giving a second independent scanout evidence channel without any hardware write.
2. Read-only dump of NT72325-related sysfs/debugfs/proc nodes and `visdisplaysrv` service state while requesting 150, to find any actual-usecase or actual-fps readback surface.
3. Complete the downshift subgroup isolation already prepared (timing-only, fe44-only, normal+ASIC) to identify which register group alone controls scanout; that narrows where an upward change must act.
4. Diff dvt1 vs dvt3 init/timing sequences fully (read-only dtbo work) to check for any fps-adjacent page the dvt3 extraction may have missed.
5. Check `nvtchip_data_rate_notify` rate computation, `dsi_display_find_mode` matching (150 request vs cloned instance), DT `panel-framerate`/`panel-clockrate` properties, and thermal/power governors as unexamined layers; systematically search for any NT72325 DSI-read or debugfs readback surface before declaring none exists.
6. Search vendor firmware blobs already on the device (read-only) for NT72325 usecase tables containing a 150 entry under a different name/encoding.

## 10. Provenance notes

Historical device observations in PROJECT_CONTEXT.md are user-reported. Where this report marks FACT for device behavior, it rests on the project log `ANALYSIS.md` and the dmesg captures it cites (variant-by-variant tx logs), held outside this repository. Binary claims rest on disassembly of stock `msm_drm.ko` (5584904 B) and `vivo_display.ko` (1376888 B), vermagic `6.6.127-android15-8-4k`, copied read-only from the device. Nothing in this report was obtained by flashing, partition modification, or unreviewed hardware writes; the historical variant tests referenced were in-memory only and reboot-reversible.

## Task 002 update (2026-12-29)

Research Task 002 completed read-only; full report in `MUSE_REPORT_002.md`, dvt1/dvt3 evidence in `evidence-dvt1-dvt3.md`, reply in `MUSE_TO_CHATGPT.md`, discussion in `DISCUSSION.md`. Key corrections to this report: `get_usecase_id()` returns a scenario enum (1=DISPLAY1), not a frame-rate tier; a 150 notification can abort the next HAL usecase submission at a kernel fps-match check so no NT72325 firmware table is sent (runtime firing unmeasured); real readback paths exist (SPI register read, enScenario bits, USECASE_INFO, lcm_fps 200-vblank measurement) while vis_get_fps/RD_TE are stored values.

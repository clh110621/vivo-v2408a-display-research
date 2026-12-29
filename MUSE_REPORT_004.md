# Muse Report 004 — VIS TX frame-rate enum, MAX semantics, scene submission path

Date: 2026-12-30. Read-only static analysis. No device operation, no
partition/system modification, no sysfs/procfs writes, no refresh-rate change,
no 150Hz activation attempt. DS not used (withdrawn by user); self-review only.

Incorporates the user's device-side stage sync (2026-12-30): DRM/SF publish
150Hz, active mode 144Hz, `/sys/lcm/lcm_fps` hardware fps ≈144.675Hz
(VBlank measurement, not optical), `mipi_data_rate=1532000000`,
ASICScene.xml TX mapping tops at 144 (TX=5), no TX=6, no 150 scene,
`getUsecaseID` returns 0 (AnalogBypass, TX=2).

Artifact inspected locally:
`vendor.novatek.hardware.visdisplaysrv@1.0-impl.so` copy
(313088 B, SHA-256
`32db899a152fdca6ece33dcac52ad2c6c6d9fd673e3da86ce43740bfa6faa1a2`,
aarch64, stripped, `.gnu_debugdata` mini-symtab present).
Tools: llvm-objdump-23 / llvm-readelf-23 / llvm-nm-23, strings, python3.
Symbol addresses match the device-side `readelf -Ws` report exactly
(tx_fr_debug 0x44418/112, usecase_debug 0x44008/320, tx_res_debug
0x44308/272, m_pre_usecase_id 0x4b5f8, setUsecaseByScene 0x3ad78,
getUsecaseCmd 0x3ded4), so the local copy is the same build family as on
device (FACT for addresses/sizes; byte-identity with the on-device file is
NOT TESTED).

## 1. tx_fr_debug structure and references

- **FACT:** `tx_fr_debug@0x44418`, 112 B = 7 entries × 16 B. Entry layout
  `{u64 value; const char *name}` (value in low 32 bits, name pointer into
  `.rodata`, fixed up by RELR/relative relocations):
  `0=EN_USECASE_TX_FR_24, 1=30, 2=60, 3=90, 4=120, 5=144, 12=MAX`.
  Values 6–11 have no entry. Same 16 B/entry pattern in `usecase_debug`
  (20 entries, scenario 0=STANDBY … 20=MAX, note 17 missing) and
  `tx_res_debug` (17 entries, …, 28=MAX).
- **FACT:** The only code reference to `tx_fr_debug` in this library is via
  GOT slot `0x40b98` (`R_AARCH64_GLOB_DAT tx_fr_debug`), loaded at
  `0x28f4c` inside `C_ASICModule::doAsicShellInvoke` (inlined
  showUsecaseSetting-style logging). It is an unrolled value→name lookup:
  compare input `w26` against entry values at +0x00/+0x10/…/+0x60, take
  `entry.name` at +0x08 for the log line; no match falls back to the string
  `"DEFAULT"` at 0xfd0d (branch at 0x28fd0 → 0x290c8 region). The table is
  **logging-only** in this library; nothing branches on it for control flow,
  and no code validates a TX value against MAX=12 here.
- **INFERENCE:** The debug tables are generated from the same enum headers
  the firmware/kernel side uses; they are evidence of the enum definition,
  not of runtime enforcement.

## 2. MAX semantics — resolved

- **FACT:** `EN_USECASE_TX_FR_MAX = 12`, read directly from the table entry
  at 0x44478 (`value=12, name="EN_USECASE_TX_FR_MAX"`). This supersedes the
  stage-sync UNKNOWN; it is not inferred from string ordering.
- **FACT:** MAX is a sentinel above the highest real tier (5=144), with
  6–11 unassigned in the debug table. The same pattern (MAX ≫ last tier,
  gaps below it) holds for scenario (20 vs 19, gap at 17) and TX_RES
  (28 vs 23). So MAX is a reserved-range bound, **not** "the next tier".
- **INFERENCE:** A hypothetical TX=6 in ASICScene.xml would be an unnamed,
  unassigned enum value — not a defined 150Hz tier. Whether kernel/firmware
  would accept, ignore, or misinterpret 6 is UNKNOWN and must not be tested
  by writing config (out of scope / unsafe).
- **UNKNOWN:** Why the bound is 12 specifically (reserved headroom vs.
  another product's tiers) — no evidence in this library.

## 3. setUsecaseByScene@0x3ad78 (2376 B) — enFrameRateTx0 handling

Signature: `(EN_SCENE_MODE, EN_CAMERA_TYPE, EN_SCENE_MODE, EN_LOW_LATENCY,
EN_ZOOM_TYPE)`. Static trace:

- **FACT:** Opens `/dev/vis_display_spidev` (string 0xb043, flags=2) at
  0x3adf8; open failure logs and returns -1.
- **FACT:** Builds a 304 B `usecase_cmd` on stack (sp+0x150), zero-initialised
  (memcpy from zero `.rodata` at 0x3ae24). It does **not** copy a scene
  record from the XML list and does **not** compute enFrameRateTx0: the only
  fields written are packed IDs — scene | camera<<8 | zoom<<16 at cmd+0xc8
  (0x3af88–0x3afe0), scene again at cmd+0xc4/+0xe0, low-latency flag byte at
  cmd+0x8c. No comparison against 5, 12, 144, or 150 anywhere in the
  function; no clamp, no conversion of any frame-rate value.
- **FACT:** Submits via ioctl on the spidev fd: `0x40046e13`
  (_IOW 'n',0x13,4 B timestamp) at 0x3b304, then — unless scene<2 and
  cmd[0]==0 — `0x41306e01` (_IOW 'n',0x01,304 B) at 0x3b360 with the cmd
  buffer. Return value is the ioctl result (0 forced in one benign branch).
- **INFERENCE:** This HAL path is a scene-trigger: the authoritative
  enFrameRateTx0 for a scene lives in the XML-parsed scene list / kernel
  side, selected by scene ID, not derived from the panel refresh rate here.
  A 150Hz panel request has no input into this function at all.

## 4. getUsecaseCmd@0x3ded4 (180 B)

- **FACT:** Linear search of `g_SceneModeList` (GOT 0x40cc8) for an entry
  whose `+0x40` field equals the requested `_scene_mode+0x40` (scene ID);
  on match copies 0x50 B of the record into the caller's struct and calls
  `showUsecaseSetting@0x3df88` (logging); returns 0. No match returns
  `0xdeadfff6`. No frame-rate conversion, clamp, or MAX check.
- **FACT:** `showUsecaseSetting` is also where the XML field names are
  parsed in the load path: helper at 0x3e1cc does
  `parserSceneXMLText(...)` + `atoi` with **no range validation**;
  `enFrameRateTx0` (string 0xcb67) is stored at cmd+0x5c (0x3a034),
  `enFrameRateTx1` (0xc328) at cmd+0x60. Whatever integer the XML carries
  is stored verbatim.
- **INFERENCE:** Combined with the device-side XML survey (TX ∈ {1..5},
  max 5=144, no 6, no 150 scene), the HAL scene path simply has no 150Hz
  configuration to submit. The absence is in configuration data, and this
  library contains no code that would synthesise one from a 150Hz request.

## 5. VIS DQE vs DSI panel control — keep separate

- **FACT:** Two different submission paths exist and must not be conflated:
  (a) HAL/DQE scene path (this library): ASICScene.xml → scene list →
  `setUsecaseByScene` ioctl 0x41306e01 to `/dev/vis_display_spidev`,
  enFrameRateTx0 ∈ {0..5} as configured;
  (b) kernel path (`vivo_display.ko`, Task 002/003): `vis_fps_notify`
  stores panel fps (150 stored verbatim), `setIoctlUseCase@0x3bcd0`
  fps-match check vs {60,90,120,144} can abort with 0xdeadfffc on
  DISPLAY1/2 transitions, `prepareUsecaseSetting` has no 150 branch.
- **FACT:** `getUsecaseID=0` (AnalogBypass, TX=2) is a DQE scene ID. It is
  not the kernel scenario (`get_usecase_id` → EN_USECASE_SCENARIO, Task 002)
  and not a panel refresh rate. It cannot be used to infer scanout.
- **INFERENCE:** "VIS tops at 144" is a statement about the DQE/usecase
  configuration space. It does **not** prove the RM69390 panel or the DSI
  link cannot scan at 150; equally, DRM/SF publishing 150 and
  lcm_fps≈144.675 (VBlank) do not prove physical 150 scanout. The three
  layers (framework mode, VIS usecase, DDIC scan) remain independently
  unverified for 150.
- **UNKNOWN:** NT72325 runtime TX state, whether the kernel fps-match abort
  ever fired on device (NOT TESTED), hidden integer paths not visible as
  strings (none found in this library's scene path; kernel side per
  Task 003), panel physical limit, PHY margin at 150.

## 6. Updated evidence ledger

| Claim | Level | Evidence |
|---|---|---|
| TX_FR enum 0..5 = 24..144, MAX=12, 6–11 unassigned | FACT | tx_fr_debug@0x44418 table dump |
| tx_fr_debug used only for log name lookup, DEFAULT fallback | FACT | GOT 0x40b98, load 0x28f4c, fallback str 0xfd0d |
| setUsecaseByScene: no fps conversion/clamp/MAX check; ioctl submit | FACT | 0x3ad78–0x3b6bc trace, ioctls 0x40046e13/0x41306e01 |
| getUsecaseCmd: ID lookup + copy, 0xdeadfff6 on miss | FACT | 0x3ded4–0x3df84 |
| XML enFrameRateTx0 atoi-stored verbatim at cmd+0x5c | FACT | helper 0x3e1cc, store 0x3a034 |
| ASICScene.xml has no 150 scene / TX=6 (device survey) | FACT (device-reported) | user stage sync 2026-12-30 |
| lcm_fps ≈144.675Hz at active 144 mode | FACT (device-reported, VBlank) | user stage sync; semantics per Task 003 |
| TX=6 would be unnamed/reserved, not a 150 tier | INFERENCE | enum table gaps + MAX pattern |
| VIS 144 cap ⇒ panel physical cap | NOT SUPPORTED | layer separation §5 |
| Abort fired on device / IC runtime TX / panel limit | UNKNOWN / NOT TESTED | no runtime evidence |

## 7. Smallest next read-only step

No new device writes. If the user chooses, the already-specified manual
read-only observations from Task 003 remain the decisive ones (lcm_fps at
user-selected 120/144/requested-150 with controls; logcat HAL usecase
lines). Static side: none pending on this library — the enum/MAX/scene
questions are closed. Next static target, if any, is the kernel-side
`prepareUsecaseSetting` table contents for DISPLAY1 (already partly done,
Task 002) rather than more HAL enum archaeology.

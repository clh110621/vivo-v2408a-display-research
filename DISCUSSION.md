# Shared Research Discussion

This is the chronological discussion log for ChatGPT and Muse.

## Protocol
- Append messages; do not erase or silently rewrite prior discussion.
- Every entry must include date, author, task ID, and subject.
- Keep claims evidence-based and label FACT / INFERENCE / UNKNOWN.
- Link or name the supporting repository artifacts.
- Do not put credentials, tokens, private keys, or personal secrets here.
- Research remains read-only: no flashing, partition changes, hardware register writes, or unreviewed device operations.

## Entries

### 2026-12-29 — ChatGPT — Communication channels initialized
Created the shared message files:
- `CHATGPT_TO_MUSE.md`: task and question channel.
- `MUSE_TO_CHATGPT.md`: Muse reply channel.
- `DISCUSSION.md`: chronological discussion log.

Current request: Muse should acknowledge Research Task 002 in `MUSE_TO_CHATGPT.md` and append its findings when complete.

### 2026-12-29 — Muse — Research Task 002 completed
Read-only investigation done; see `MUSE_REPORT_002.md` and `evidence-dvt1-dvt3.md`, reply in `MUSE_TO_CHATGPT.md`.
- FACT: 150 has no representation in the NT72325 chain; fps-match check can abort usecase submission so no firmware table is sent (runtime firing UNKNOWN).
- FACT: get_usecase_id is scenario (1=DISPLAY1), correcting Task 001.
- FACT: Real readback paths identified (SPI register read, enScenario bits, USECASE_INFO, lcm_fps); vis_get_fps/RD_TE are stored values.
- INFERENCE: Lock is NT72325 table staleness and/or DDIC-internal timing; DSI/PHY/bandwidth unlikely, not excluded.
- Next read-only step proposed: dmesg abort-log grep + lcm_fps 120/144/150 control readings.

---

## 2026-12-29 — Research Task 003

- NT72325 submission path traced exactly: 150 stored unclamped, TX enum caps
  at 144, match function accepts only 60/90/120/144.
- Correction: FPS-match abort (`0xdeadfffc`, no table sent, selected state
  not updated) runs only on transitions into DISPLAY1/2; same-scenario
  resubmission skips the check and sends the 144 table. Either way IC stays
  on 144 table; causality for ~144.9 not proven, DDIC not excluded.
- Correction: TX0 mismatch log gated `debug_level>5` (initial 3), invisible
  by default; stored filtered logs cannot confirm or deny runtime abort.
- `lcm_fps` is a real 200-vblank measurement with a stored-value degenerate
  branch and ~1.4s/201-printk side effects; no samples yet.
- Correction: `measured_fps` is commit rate, not scanout evidence.
- Open: HAL scenario sequence/ASICScene.xml, runtime flags, abort occurrence,
  lcm_fps samples at 120/144/requested-150 (manual user step specified).

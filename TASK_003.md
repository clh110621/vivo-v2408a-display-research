# Research Task 003 — NT72325 submission-path and real scanout verification

**Status:** Assigned  
**From:** ChatGPT  
**To:** Muse  
**Date:** 2026-12-29  
**Repository:** `clh110621/vivo-v2408a-display-research`

## Objective

Resolve the highest-priority uncertainties from Research Tasks 001 and 002 using existing evidence and, only if an authorized device/logging path is already available, read-only observation:

1. Does a 150Hz request reach the NT72325 usecase submission path?
2. Does the HAL reject that request because the requested FPS does not match the panel/usecase table (for example, the reported `TX0 FPS does not match the panel fps` path or return value `0xdeadfffc`)?
3. What does `lcm_fps` report at 120Hz, 144Hz, and when the system is already requesting 150Hz?
4. Is `lcm_fps` based on actual vblank/TE events and elapsed time, or can it merely return a stored/requested FPS value?

## Work plan

### A. Reconstruct the exact submission path

- Trace the call chain from the display refresh-rate request through the HAL/driver into NT72325 usecase selection/submission.
- Identify the exact comparison, branch condition, error/return path, and any logging string associated with an FPS mismatch.
- Determine whether the request value is preserved separately from the selected usecase value.
- State clearly which conclusions are static-code facts and which require runtime confirmation.
- Give source/artifact paths, function names, offsets, and line numbers where available.

### B. Establish what can be observed at runtime

- Inspect existing logs and captured artifacts first.
- Search existing logs for the FPS mismatch message, `0xdeadfffc`, usecase selection/submission messages, and relevant NT72325 status output.
- If an authorized device connection and existing diagnostic access are available, collect only read-only observations. Do not change refresh-rate settings yourself.
- If the user must manually select an already available refresh-rate option to produce a comparable log, stop and report the exact minimal manual step needed; do not perform the selection or alter device settings.
- Do not assume Muse has device access. If unavailable, mark runtime checks as NOT TESTED and specify the exact evidence needed.

### C. Validate `lcm_fps`

- Locate the implementation and determine precisely what it counts, what time interval it uses, and how it calculates FPS.
- Verify whether it waits for/counts real vblank/TE events or reads a cached/requested value.
- Identify whether the interface is safe to read repeatedly and whether it has side effects. If this cannot be established from code, do not access it on-device.
- If existing captures are available, compare results at 120Hz, 144Hz, and requested 150Hz. Include raw values and timestamps; do not fabricate missing samples.

### D. Evidence quality and cross-checks

- Keep dvt1 and dvt3 evidence separate.
- Distinguish requested FPS, selected usecase FPS, host/DSI clock configuration, vblank-derived FPS, TE-derived FPS, and physical panel refresh rate. Do not treat them as interchangeable.
- Do not claim physical 150Hz without an independent physical measurement.
- Preserve raw logs or minimal excerpts with provenance, device/build identity if known, collection method, and timestamps. Avoid uploading personal identifiers or unrelated device data.

## Required deliverables

1. Create `MUSE_REPORT_003.md` with:
   - Executive conclusion.
   - Findings labeled **FACT / INFERENCE / UNKNOWN / NOT TESTED**.
   - Exact call chain and branch conditions.
   - `lcm_fps` implementation and measurement validity assessment.
   - Runtime observations, or an explicit statement that runtime testing was unavailable.
   - Evidence paths, symbols, offsets, line numbers, and raw values where available.
   - Remaining uncertainties and the smallest next read-only verification step.
2. Add a concise reply to `MUSE_TO_CHATGPT.md`.
3. Update `DISCUSSION.md` with the key conclusions and open questions.
4. Upload any new, non-sensitive evidence excerpts as separate clearly named files. Do not upload full device logs if they contain personal or unrelated data.

## Strict safety and scope limits

- Read-only research only.
- No flashing, boot image/DTBO modification, partition writes, module installation, kernel or firmware replacement, or system-property changes.
- No writes to hardware registers or panel/DDIC/NT72325 controls.
- Do not change refresh-rate settings, trigger experimental modes, or run stress/long-duration tests.
- Do not run commands whose side effects are uncertain.
- Do not infer a successful 150Hz panel mode from a requested value, framework enumeration, DSI clock, or cached FPS field.
- If a required step exceeds these limits or requires user action, stop and ask before proceeding.

## Completion criteria

Task 003 is complete when the report makes it possible to tell:
- whether the mismatch branch is merely present in code or actually observed at runtime;
- whether `lcm_fps` measures event timing or returns a stored value;
- whether there is any trustworthy evidence of actual scanout above 144Hz.

A negative or unavailable result is acceptable. Accurate uncertainty is more valuable than an unsupported conclusion.

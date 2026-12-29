# V2408A Display Research — Project Context

## Goal
Investigate, with a read-only and evidence-first workflow, whether the vivo V2408A display path based on BOE RM69390 can support a refresh rate above the currently observed approximately 144.9 Hz, with 150 Hz as the research target.

## Reported observations
The following are user-reported historical observations. They have not been independently reproduced or verified by this repository.

- A system-level 150 Hz mode was added; after an HWC restart, SurfaceFlinger reportedly recognized 150 Hz and the Settings UI showed 150 Hz as the maximum.
- A DSI host configuration value of 1595833333 was investigated.
- Several paths/variants were tried, including timing-switch, ASIC, higher, fe44, commit, and 42/43.
- An nvtchip notification with arg=150 and a usecase transition from 0 to 1 were investigated.
- A var31 120 Hz res-switch register group reportedly moved scanning to 120 Hz.
- Attempts to push to 150 Hz reportedly produced system/kernel log readings around 144.9 Hz.
- An 8a0f change reportedly caused the device to remain locked at 90 Hz.
- NT72325 internal usecase state reportedly has no readback available.
- The approximately 144.9 Hz log value is not an independent physical TE measurement; write activity alone does not prove the panel accepted or applied a setting.

## Hypotheses — not established facts
- A refresh-rate cap in the NT72325 usecase path.
- RM69390 DDIC initialization or oscillator configuration constraints.
- Panel firmware limits or refresh-rate table selection.
- DSI host timing or lane PHY constraints.

## Evidence rules
- Label every conclusion FACT, INFERENCE, or UNKNOWN.
- For source-code claims, include repository path, symbol/function, and line numbers or commit reference.
- Distinguish framework-reported mode, driver state, controller state, and independently measured physical refresh.
- Do not treat a successful register write or UI label as proof of actual panel refresh.

## Safety and scope
- Read-only research first.
- Do not modify partitions, flash firmware, or run unreviewed hardware/register writes.
- Do not upload passwords, tokens, private keys, account identifiers, or other secrets.
- Any proposed experiment that changes hardware state must be clearly separated from source analysis and must not be executed as part of this research.

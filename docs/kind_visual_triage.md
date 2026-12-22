# Kind Visual Triage Protocol

## Purpose

Use visual evidence to review the 38 entity-kind candidates currently labeled "mappable" by asset co-occurrence, before lowering any lift/agreement threshold or promoting a kind-to-asset association into engine code.

This is a review protocol, not a mapping table. It intentionally contains no ROM-derived sprites, screenshots, dumps, or private analysis files.

## Why visual review comes first

High co-occurrence with a shared asset family can be caused by assets loaded across many levels, rather than an entity using that sprite. A low lift score is therefore not enough to reject a candidate, and co-occurrence alone is not enough to accept it. Visual inspection should be an independent evidence channel.

## Contact-sheet layout

For each candidate kind, show:

- raw kind ID and candidate asset/frame ID;
- sprite/frame at a readable enlarged scale, preserving transparency where possible;
- asset family/name and the evidence metric currently used (level count, co-occurrence, lift/agreement);
- a small set of level/object examples that produced the candidate, with level identifiers and object parameters where available;
- blank manual-review fields: **confirmed**, **plausible**, **rejected**, or **unclear**;
- reviewer note explaining the visual match or mismatch.

Keep sheets consistently scaled and ordered by kind ID. If a candidate has several possible assets, show alternatives side by side rather than only the top-ranked match. Include a neutral/empty option where available to avoid forcing a match.

## Review rules

1. Review appearance and animation/frame family independently from behavior or gameplay semantics.
2. Confirm only when the sprite appearance is a convincing match and evidence is not explained solely by a globally shared asset.
3. Plausible means visually compatible but ambiguous; do not treat it as confirmed engine mapping.
4. Rejected means a clear visual mismatch. Unclear means the sheet lacks enough context or resolution.
5. Record counterexamples and disagreements, not just supporting examples.
6. Do not lower thresholds automatically after review. Recompute metrics only for candidates supported by visual evidence and retain the old values for comparison.
7. A kind may map to a family or animation set rather than a single direct sprite index. Do not infer direct indexing from a visual match.

## Preliminary visual review (user/OpenCode report, 2026-12-22)

A 38-cell contact sheet was generated and reviewed locally. This section records the reported visual judgment; the sheet and private source data are not committed here, and the review has not been independently reproduced from the underlying assets.

- **Plausible low-confidence visual associations:** kinds 0/11 with `frames_special`; 1/2/3/4 with the corresponding Baelog/Olaf/Fang/Scorch frame families; 16/21/24 with `interact_button`; 18 with `interact_switch`; 26/27/28 with `interact_key_slots_1`; 93 with `push_block`; 17/32/40/94/142/171 with `bomb`; 43/48 with `projectile_fireball`; 47 with `enemy_spikes`; 20/36/62 with `gas`; and 133/181/188/206/209/217/218/221 with character frame families.
- **Independent corroboration reported:** kind 29 → `items_keys`, described as an already confirmed collectible.
- **Anomaly requiring follow-up:** kind 152 → `fart`; the displayed sprite did not visually match the kind's apparent role. Do not promote this association based on co-occurrence alone.

The report notes that many kinds share the same asset, so the sheet supports visual plausibility, not kind-specific asset resolution, direct indexing, or behavior. Before implementation, keep the confidence field separate from gameplay behavior and collision.

## Suggested local review table

Keep the full table and contact sheets local. Suggested columns:

`kind`, `candidate_asset`, `levels_seen`, `cooccurrence`, `lift`, `visual_status`, `reviewer`, `notes`, `counterexample`

The repository should receive only a sanitized summary: counts by status, method, limitations, and confirmed/plausible findings with non-proprietary identifiers if safe. Do not commit ROM/ISO/WAV files, extracted sprite pixels, raw dumps, generated proprietary sheets, or private full CSV/JSON reports.

## Exit criteria

- Every candidate has a review status, including unclear/rejected.
- Alternative assets and counterexamples are preserved.
- Confirmed visual evidence is separated from behavioral inference.
- Any proposed threshold change is justified by the reviewed subset and compared against the original baseline.
- Engine changes remain a separate task and require runtime/reference confirmation.

## Current scope

The local triage reported 38 "mappable" candidates, 31 undefined candidates, and 3 probable region/auxiliary objects. This protocol covers only the 38 visual candidates; it does not classify the other groups or claim that any candidate is already confirmed.


## Engine-side confidence gate (reported 2026-12-22)

The local engine implementation reported by OpenCode exports a `confidence` field (`high`/`low`) in the kind manifest and currently totals **92 high + 34 low = 126 mapped kinds**. Kind 152 is excluded from this candidate promotion; kind 29 remains independently corroborated. The reported self-test is **50 checks, 0 failures**, including low-confidence entities not collecting or dealing damage and high-confidence controls retaining those interactions.

These results are implementation/test claims from the local branch and have not been independently run from this documentation PR. The confidence field should remain a rendering/evidence gate, not a substitute for proven kind semantics. A review of the engine also spotted a separate direct Baelog sword-attack path that checks enemy role but apparently does not check `low_confidence`; until that path is gated and tested, the broad statement that low-confidence entities cannot affect gameplay is not yet fully established. Do not describe the 50-check suite as covering this bypass unless a dedicated regression test is added.

# SNES Script VM — handler analysis ledger

> Working protocol and progress ledger, 2026-12-22. This is not a complete VM specification.
>
> **Provenance:** Existing addresses, counts, and observations are static-analysis results reported by the user/OpenCode. They have not been independently reproduced here. No ROM, game assets, full dumps, executable, or private analysis reports belong in this repository.

## Purpose

The VM structure is substantially identified, but its behavior is not fully reconstructed. This document makes the remaining handler-by-handler work auditable and prevents guesses from silently becoming specifications.

Keep the existing overview in [snes_script_vm.md](snes_script_vm.md) as the structural summary. Add handler findings here only when they have a concrete evidence trail.

## Established structural context (reported)

- Dispatcher: `$80:C966`; reads an opcode through `[$64],Y`, increments Y, masks to 8 bits, doubles the opcode and dispatches through `JSR ($E06C,X)`.
- Dispatch table: `$80:E06C`; 232 destinations reported, with 24 slots not yet classified.
- Script-related arrays: `$0DB7/$0DDF/$0E07`, reportedly populated from 21-byte records in bank `$82`; loader at `$E660`; scripts reported in bank `$83`.
- Operand reader: `$DFBB/$DFBE`, reported eight-case lookup.
- Operand sizes: exact size reported for all opcodes; size is not equivalent to semantic understanding.
- Some effects reported: opcodes 47/164 mark tiles; 168/169 register an entity; 32 initializes.
- Roughly 180 handlers remain branchy, may share tails, and may be entered in the middle of instruction sequences.
- Loop entry at `$C95A` is not located by a direct `JSR`; script termination is not proven without stack/control-flow modeling; the selector for the 21-byte records has no confirmed direct caller.

These are reported findings, not independent verification or a claim that all opcodes are understood.

## Reported slot-level status (updated 2026-12-22)

A private local report supplied by the user/OpenCode classifies all 256 slots associated with the `$E06C` table as follows. The full CSV, `build/analysis/handler_status.csv`, remains private and is not included in the repository.

| Reported status | Count | Meaning / examples |
|---|---:|---|
| **Confirmed** | 6 | Body read and effect demonstrated; opcodes 32, 47, 164, 168, 169, 244 |
| **Partial** | 219 | Effect observed, full semantics still open; examples include 0–17 |
| **Unresolved** | 6 | No effect observed in trace; opcodes 18, 28, 102, 103, 110, 111 |
| **Invalid — not code in bank `$80`** | 24 | Examples include 158, 219, 221, 223 |
| **Invalid — points to text** | 1 | Opcode 242 |

These categories sum to 256. They describe the supplied report's classification, not an independently reproduced trace. “No effect in trace” does not prove a handler is inert or unreachable; “partial” does not mean its entire behavior is known. Preserve the report's definitions when comparing future results.

## Evidence labels

Use one label per claim, not one label for an entire handler:

- **Confirmed (static):** directly supported by instruction bytes, control-flow proof, or exact cross-reference; state assumptions are explicit.
- **Strong evidence:** multiple independent clues support an interpretation, but a caller, state dependency, or path remains unproven.
- **Tentative:** plausible reading with unresolved alternatives; must not drive runtime behavior.
- **Unknown:** insufficient evidence or contradictory paths.
- **Dynamic-confirmed:** observed in an original-game debugger or a running SNESRecomp trace, with scene/input/state noted. Do not use this label for static inference.

A handler may have confirmed operand consumption and unknown gameplay semantics.

## Per-handler worksheet

Copy this template into a focused note or a ledger row when starting analysis. Do not fill unknown fields with guessed names.

### Opcode `$XX` / destination `$BB:AAAA`

- **Status:** Unknown
- **Evidence source:** static bytes / cross-reference / dynamic trace (identify artifact, not proprietary dump)
- **Entry point:** exact destination; note if it is inside another decoded instruction or shared region
- **Instruction boundary confidence:** confirmed / tentative / unresolved
- **Incoming paths:** dispatch-table slot, branch, JSR/JSL, indirect caller, other
- **Bytes and disassembly:** summarize relevant instruction sequence; avoid publishing full ROM-derived dumps
- **Operand bytes consumed:** exact / minimum / uncertain; distinguish opcode byte from operands
- **Cursor Y behavior:** increments, writes, branches, or unknown
- **Registers on entry:** A/X/Y widths and values only when proven; flags and E/M/X state assumptions
- **Entry-state assumptions:** M/X widths, Y, script pointer/bank state `$64..$66`, and entity/context field `$3E`; distinguish observed state from assumed contract
- **RAM reads:** address, width, indexing, and what is actually established
- **RAM writes:** address, width, and whether value/meaning is proven
- **Calls / branches:** target and condition; identify shared tails and mid-instruction entries
- **Return / termination behavior:** RTS/RTL, stack effects, non-returning path, or unknown
- **Caller contract:** what callers set and consume after return; unproven assumptions listed
- **Observed gameplay effect:** only if tied to trace or strong evidence
- **Alternative explanations:** at least one when semantics are not proven
- **Open questions:** concise next questions
- **Next action:** one smallest useful disassembly or trace step

## Shared-code and overlapping-entry rules

1. Do not assume every dispatch destination is a routine boundary. A target may be a branch into a shared tail or the middle of an instruction stream.
2. Keep the original entry address and the shared-code address separate in notes. Record the path that reaches each.
3. Decode instruction boundaries from each entry context; if streams disagree, mark the region ambiguous instead of forcing one global disassembly.
4. Before attributing an effect to an opcode, trace the complete path from its entry through shared code and back to the caller.
5. Compare callers of shared helpers. A common destination does not imply common arguments or identical behavior.
6. Treat stack manipulation as a control-flow dependency. A PLA/PLY/PLX/PLB/PLD sequence followed by RTS is not proof that a return address is discarded.
7. Do not infer script termination from a BRK byte encountered in a linear sweep; verify whether the byte is an instruction boundary in the relevant execution path.

## Shared tails to track explicitly

The user/OpenCode report identifies shared-tail candidates at `$C97B/$C97C` and `$E990/$E992`. Treat these as reported overlap points, not independently confirmed routine boundaries.

For each affected handler, record:
- its dispatch entry and the exact path to the shared tail;
- state at entry to the tail (M/X, Y, `$64..$66`, `$3E`, flags/stack when known);
- which bytes/instructions are common and which paths diverge;
- whether the tail returns to each caller and what that caller expects afterward.

Do not count a shared tail as a second complete handler analysis unless its entry contract or behavior differs and that difference is documented.

## Prioritization

Work in small slices, preferably one shared helper or a few handlers that converge on it:

1. Start with handlers that have a useful caller/branch cross-reference and a short path.
2. Compare handlers that converge on the same helper (e.g. the reported convergence around `$E4C7`) to identify shared contracts and entry-specific state.
3. Track writes to script cursor/bank/offset and stack state before trying to assign gameplay names.
4. Follow the loader `$E660` backward to its callers and selector source; keep this as a separate structural question from individual opcode semantics.
5. Revisit loop entry `$C95A` and termination only when a caller, indirect dispatch, stack model, or runtime trace provides a concrete lead.
6. Prefer a debugger on the original game or a functioning SNESRecomp host trace for dynamic claims. Static work can continue incrementally, but must remain explicit about its limits.

## Progress summary

| Area | Current reported state | Remaining proof |
|---|---|---|
| Dispatcher `$C966` / table `$E06C` | Structure identified; supplied report classifies all 256 slots: 6 confirmed, 219 partial, 6 unresolved, 24 invalid bank-`$80` code targets, 1 text target | Independently reproduce trace classifications; clarify reachability and handler semantics |
| Operand sizes | All opcode sizes reportedly exact | Verify per-handler cursor behavior and semantic effects |
| Handler bodies | 6 confirmed, 219 partial, 6 unresolved per supplied private status report; shared/overlapping code noted | Individual paths, shared-tail contracts, RAM effects, caller assumptions |
| Loader `$E660` | 21-byte bank-`$82` records and arrays reported | Find caller and index selector |
| Loop `$C95A` | No direct `JSR` located | Find indirect entry/caller |
| Script termination | Not statically demonstrated | Model stack/control flow or observe runtime |
| Known effects | 47/164 tile marks; 168/169 entity registration; 32 initialization reported | Trace end-to-end and validate assumptions |

## Data hygiene

Commit only concise technical summaries, addresses, evidence labels, and reproducible scripts/tests that do not contain proprietary game data. Never add ROMs, ISOs, WAVs, executables, full memory dumps, extracted assets, or private reports. Keep uncertainty visible; a blank/unknown field is preferable to invented semantics.

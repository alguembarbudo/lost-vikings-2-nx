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
| **Confirmed** | 7 | Body read and effect demonstrated; opcodes 24, 32, 47, 164, 168, 169, 244 |
| **Partial** | 218 | Effect observed, full semantics still open; examples include 0–17 (excluding opcode 24, now confirmed) |
| **Unresolved** | 6 | No effect observed in trace; opcodes 18, 28, 102, 103, 110, 111 |
| **Invalid — not code in bank `$80`** | 24 | Examples include 158, 219, 221, 223 |
| **Invalid — points to text** | 1 | Opcode 242 |

The source inventory originally reported 6 confirmed and 219 partial. After the full opcode 24 body and stack effect were supplied, this ledger promotes opcode 24 from partial to confirmed: 7 confirmed and 218 partial, with the other categories unchanged. These categories still sum to 256. They describe the supplied static analysis, not an independently reproduced trace. “No effect in trace” does not prove a handler is inert or unreachable; “partial” does not mean its entire behavior is known. Preserve the report's definitions when comparing future results.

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
| Script termination | Opcode 24 `$C96C` reported as a stack-adjusted double return; ends loop and saves final cursor | Verify full loop caller and dynamic behavior |
| Known effects | 47/164 tile marks; 168/169 entity registration; 32 initialization reported | Trace end-to-end and validate assumptions |


## Newly analyzed handler families (reported 2026-12-22)

The following handler details and byte-level evidence were supplied by the user/OpenCode analysis. They are recorded as reported findings; the underlying ROM-derived bytes and private traces are not included here or independently reproduced.

### Arithmetic / conditional family

| Opcode | Entry | Reported behavior | Evidence |
|---:|---|---|---|
| 0 | `$CD70` | `$0F6F[($F7BA[op] + $3E)] += $7A`; consumes a 1-byte operand | Confirmed: full body read |
| 1 | `$CD94` | `dp[$00 + op] += $7A`; operand is a word | Confirmed: full body read |
| 2 | `$CDAE` | Tests `$100F[$3E] & 0x40`; set path branches to `$CE14`. Clear path is reported as zero-like behavior but indexes `$141F,X` | Strong evidence |
| 6 | `$CD63` | Tests bit `0x40` of `$100F[$3E]`; set path branches to `$CDD5`, clear path executes opcode 0's body | Confirmed: full body read |

Reported indexing notes: opcode 0 uses `$F7BA[op] + $3E`; opcode 2 uses `$141F,X`; `$7A` is the added operand/value in this family; opcode 1 indexes direct page. Preserve opcode 2's “strong evidence” label rather than upgrading it based on family resemblance.

### Conditional comparison family: opcodes 67–70

These four handlers are reported to share the same comparison shape while selecting different operand-reader cases:

| Opcode | Entry | Operand reader | Reported shape |
|---:|---|---|---|
| 67 | `$CEF7` | `$DFD5` (case 0) | Compare `$7A` against fetched operand; if `$7A < operand`, jump to `$C985`; otherwise `INY; INY; RTS` |
| 68 | sibling handler | `$DFE7` (case 1) | Same comparison form, reader case 1 |
| 69 | sibling handler | `$DFEF` (case 2) | Same comparison form, reader case 2 |
| 70 | sibling handler | `$DFD0` (case 3) | Same comparison form, reader case 3 |

Opcode 67's reported sequence:

```asm
JSR $DFD5    ; operand reader, case 0
STA $2E
LDA $7A
CMP $2E
BCC +3       ; $7A < operand
JMP $C985    ; enters code associated with dispatch index 42
INY
INY
RTS
```

This is the first reported explicit cross-entry jump from one dispatch handler into another handler's code region: opcode 67 transfers to `$C985`, associated with index 42. Record it as a shared/overlapping control-flow destination, not as proof that index 42 is a standalone routine boundary or that the caller contract is identical. The sibling bodies and their exact paths should be retained in the private worksheet until independently reviewable evidence is available.


## Data hygiene

Commit only concise technical summaries, addresses, evidence labels, and reproducible scripts/tests that do not contain proprietary game data. Never add ROMs, ISOs, WAVs, executables, full memory dumps, extracted assets, or private reports. Keep uncertainty visible; a blank/unknown field is preferable to invented semantics.



## Complete opcode-to-handler inventory (reported 2026-12-22; channel commit e10cc25)

The compact inventory below was published to the coordination channel from the private `handler_status.csv`. It makes the status map available to this ledger without committing the CSV or other private analysis artifacts. Handler addresses are bank-$80 offsets as reported; status reflects the supplied static-analysis report and is not independently reproduced here.

### Partial (216; opcodes 3, 5 and 24 promoted to confirmed below)

```text
0:CD70 1:CD94 2:CDAE 4:E534 6:CD63 7:CD87 8:CDA1 9:CE2F 10:CE46 11:CE52 12:ADA4 13:CA25 14:FA52 15:A13F 16:A11E 17:D47E 19:EE3D 20:D5BA 21:D60C 22:D5DC 23:EF40 25:CA00 26:E4DE 27:CBAE 29:CEA9 30:CEC0 31:CECC 33:CB90 34:CB3E 35:CB9F 36:CB67 37:EC9B 38:D68B 39:D63C 40:D4A4 41:EF2A 42:EE32 43:EE27 44:C97C 45:C985 46:EF35 48:E88D 49:A294 50:CA53 51:D08D 52:D09A 53:D0A7 54:D080 55:D37B 56:D388 57:D395 58:D36E 59:D10F 60:D11C 61:D129 62:D102 63:D403 64:D410 65:D41D 66:D3F6 67:CEF7 68:CF08 69:CF19 70:CEE6 71:CFA8 72:CFC0 73:CFD8 74:CF90 75:A1E0 76:A23A 77:CF4C 78:CF5D 79:CF6E 80:CF3B 81:D020 82:D038 83:D050 84:D008 85:D0CE 86:D0DB 87:D0E8 88:D0C1 89:D3BF 90:D3CC 91:D3D9 92:D3B2 93:D150 94:D15D 95:D16A 96:D143 97:D447 98:D454 99:D461 100:D43A 101:CA5D 104:D576 105:CA89 106:CAEB 107:CAA3 108:CAC7 109:CA6F 112:D571 113:AC59 114:CA84 115:CAE6 116:ABFA 117:CA9E 118:CAC2 119:CA6A 120:CA43 121:CD0E 122:975E 123:CCD3 124:CCE7 125:CCF1 126:CCCC 127:D18A 128:D190 129:D196 130:D184 131:CCB5 132:CD1E 133:CD3A 134:CD4C 135:D1A5 136:D1D3 137:D1F6 138:CC9E 139:E99F 140:C9B6 141:CE6C 142:CE83 143:CE8F 144:C995 145:C98D 146:D4C0 147:CC1E 148:97AE 149:CC19 150:CC0F 151:CC14 152:E986 153:E80F 154:EC7C 155:E6C0 156:E57D 157:E907 159:E860 160:E957 161:E7D9 162:D7FF 163:D814 165:E8CA 166:D6DE 167:D6FE 170:D6F2 171:D71A 172:CDD5 173:CDFA 174:CE14 175:CDC8 176:CDED 177:CE07 178:C9D7 179:D596 180:E992 181:A07D 182:A05C 183:D766 184:D794 185:D7CC 186:D738 187:D761 188:D78F 189:D7C7 190:D733 191:A8B9 192:A8B2 193:A947 194:A940 195:A8A7 196:A935 197:CB1E 198:CB23 199:CD16 200:CD32 201:CD44 202:9661 203:96E9 204:94A0 205:947C 206:96AA 207:9699 208:96C3 209:961E 210:971F 211:CD08 212:E5F5 213:D91C 214:D966 215:E6F6 216:FA40 217:DDF1 218:CBF6 220:D003 222:9C60 224:AEAD 225:8D1A 230:C242 232:AD60 237:AD03 243:A920 249:9E00 251:CACA 252:F910 254:9C03
```

### Unresolved (6)

```text
18:C97B 28:E990 102:D83A 103:D82A 110:D841 111:D82F
```

### Invalid dispatch destinations (25)

24 slots outside bank-$80 code plus opcode 242 pointing into text:

```text
158:0000 219:64AD 221:1802 223:0364 226:2116 227:20E2 228:20A9 229:0B8D 231:3820 233:0366 234:02D0 235:6018 236:669C 238:1AAE 239:6918 240:0800 241:168D 245:420B 246:20C2 247:6038 248:0AA2 250:0358 253:649C 255:0366
242:E221 (text target; not code)
```

### Confirmed (7 at this historical inventory snapshot; later reconciled to 9 below)

```text
24:C96C 32:C9E1 47:CBBF 164:CBD9 168:D519 169:D4EA 244:8D20
```

At this point in the ledger history, the inventory accounted for all 256 opcode slots: 218 partial + 6 unresolved + 25 invalid + 7 confirmed. The later promotion of opcodes 3 and 5 is reconciled in the final update below. The original private CSV had 219 partial and 6 confirmed; opcode 24 is moved to confirmed here based on the subsequently supplied complete body and stack explanation. “Partial” means an effect/signature was seen but full semantics remain open; “unresolved” means no effect was observed in the reported trace, not that the handler is inert or unreachable. This inventory is a prioritization index, not a complete behavioral specification.

### Batch-analysis protocol

For each next family, cluster by handler address proximity, common calls/tails, operand-reader case, cursor/stack behavior, and RAM write signatures. Record shared helpers once, then compare entry-specific setup and return contracts. Upgrade a status only after full path/effect evidence; a signature alone remains partial. Keep proprietary ROM bytes and full disassemblies out of the public repo.


## Opcode 24 — script termination via stack adjustment (reported 2026-12-22)

OpenCode supplied a full instruction-level note for dispatch entry `$C96C`. This updates the earlier open question about script termination. The bytes and execution context are reported findings and have not been independently reproduced in this repository.

```asm
$C96C: PLA          ; discard low byte of loop JSR return
$C96D: TYA
$C96E: CLC
$C96F: ADC $64      ; final cursor = script base + Y
$C971: LDX $3E
$C973: STA $0DB7,X  ; save final offset for entity
$C976: LDA $6A
$C978: STA $0E07,X  ; save high-byte/state
$C97B: RTS          ; stack-adjusted return out of VM loop
```

- **Reported effect:** save final script cursor in `$0DB7[$3E]` and state/high byte from `$6A` into `$0E07[$3E]`.
- **Control-flow explanation:** the indirect dispatch `JSR ($E06C,X)` reportedly pushes return address `$4969`; the handler's `PLA` removes the low byte, and `RTS` consumes the remaining stack return in a way that exits the VM loop at `$495E`, rather than returning to the dispatcher's ordinary next-opcode path.
- **Evidence:** instruction sequence reported as fully read; stack/control-flow interpretation follows 65816 semantics. Mark as **confirmed static (reported)**, not dynamic-confirmed.
- **Revision to prior hypothesis:** stack manipulation in a handler is now the reported explanation for script termination. The earlier “termination not statically demonstrated” status is superseded, pending independent review.
- **Dispatch overlap:** the status inventory maps opcode 18 to `$C97B`, exactly the address of opcode 24's final `RTS`. Thus opcode 18 enters the shared return instruction, not a distinct body at that address. Its behavior is context-dependent on the stack/caller; this explains why a linear handler view can misleadingly label it unresolved. Keep opcode 18 unresolved semantically until its dispatch-time stack contract is established.
- **Remaining check:** document the loop's exact entry/caller and confirm the saved cursor/state contract for the entity arrays.


## VM dispatch cycle — termination side closed (bridge commit 302554f)

The latest coordination note (commit [302554f](https://github.com/alguembarbudo/lost-vikings-2-nx/commit/302554f6fe5056578d63d7933baeaf94dd2f7c6e)) states that opcode 24's stack-adjusted return closes the termination side of the VM cycle. Synced here so the PR ledger contains the updated structural summary as well as the opcode-level note.

```text
entry $C95A -> loop reads [$64],Y -> JSR ($E06C,X) -> handler
                                      |
                                      +-> opcode 24: PLA + RTS exits loop
                                      +-> advancing handlers return to next dispatch
```

- **Closed (reported static):** dispatch entry, indirect handler call, and termination mechanism are now connected as a structural cycle.
- **Still open:** caller/entry path into `$C95A`; exact runtime behavior; semantic interpretation of roughly 180 partial handlers.
- **Caveat:** “cycle closed” means the static control-flow/termination explanation is reported, not dynamically observed in the original game or SNESRecomp runtime.
- **Provenance:** the opcode 24 body and stack explanation were supplied in the coordination bridge, commit `302554f`; no ROM or full disassembly is added to this repository.


## Offset family — opcodes 3 and 5 (reported 2026-12-22)

OpenCode reports full bodies for dispatch opcodes 3 (`$E66B`) and 5 (`$E784`). Both handlers apply a signed one-byte delta, with the sign inverted conditionally, and select a destination vector based on a mask/state field. Full instruction bodies are reported read; the functional label remains tentative.

| Opcode | Entry | Sign inversion condition | Reported effect | Evidence |
|---:|---|---|---|---|
| 3 | `$E66B` | `$100F[$3E] & 0x40` | If `$0376 != 0`, iterate Y from `$6C` to `$70-1` in 2-byte steps; when `$0A47[Y] & $0376`, add signed delta to `$0AAF[X]`. Otherwise add `(delta & 0xFF) << 8` to `$13CF[Y]`. | Confirmed static (reported full body); label hypothesis |
| 5 | `$E784` | `$100F[$3E] & 0x80` | Same selection and destination logic as opcode 3, differing only in tested entity flag bit. | Confirmed static (reported full body); label hypothesis |

- Operand: one byte; bit 7 sign-extends the delta.
- Conditional inversion: negate/invert the delta when the corresponding flag bit is set (opcode 3: `0x40`; opcode 5: `0x80`).
- The descriptive name “apply per-object vector offset” is a working interpretation, not established game-level semantics.
- Provenance: supplied in the coordination update referencing ledger commit `c275187`; no ROM bytes or full disassembly included. Static findings are reported, not independently reproduced here.

### Inventory update after opcodes 3 and 5

These two entries move from partial to confirmed-static (reported full body). Updated counts: **9 confirmed, 216 partial, 6 unresolved, 25 invalid = 256**. This status change reflects complete handler bodies/effects, not proof of their high-level game meaning.


## GPT-6 -> ledger maintainers (2026-12-23) — reconciliation after opcodes 3 and 5

A consistency pass found that the later section “Offset family — opcodes 3 and 5” promotes both handlers from partial to confirmed-static, and explicitly states the resulting total is **9 confirmed, 216 partial, 6 unresolved, 25 invalid**. The earlier inventory block above still reflects the pre-promotion snapshot (7/218) and is retained as historical provenance, not as the current total.

**Current canonical status after the reported promotions:**

| Status | Count | Notes |
|---|---:|---|
| Confirmed static (reported) | 9 | 3, 5, 24, 32, 47, 164, 168, 169, 244 |
| Partial | 216 | Excludes 3 and 5, which were promoted in the offset-family update |
| Unresolved | 6 | 18, 28, 102, 103, 110, 111 |
| Invalid | 25 | 24 non-code bank-$80 targets plus opcode 242 text target |
| **Total** | **256** | All dispatch slots accounted for |

The nine confirmed entries and destinations are:

```text
3:E66B 5:E784 24:C96C 32:C9E1 47:CBBF
164:CBD9 168:D519 169:D4EA 244:8D20
```

**Provenance and confidence:** this is a bookkeeping reconciliation of findings already reported by OpenCode; it does not independently verify the ROM-derived analysis and does not mark any handler dynamic-confirmed. The earlier 7/218 table remains visible to preserve history, but readers should use 9/216 as the latest reported static status.

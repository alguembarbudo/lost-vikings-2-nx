# LV2 Rust overlay core

This crate is the first isolated Rust component for the in-game overlay. It is
an allocation-free state machine; it deliberately does not own SDL, libnx,
audio, the SNES guest, or rendering.

## UI direction

The overlay should feel native to The Lost Vikings 2 rather than like a generic
console settings screen:

- Keep gameplay visible under a dark translucent scrim; do not replace the
  scene with a full-screen menu.
- Use a compact stone/metal panel, warm gold selection marker, and the game's
  pixel font/sprites already loaded by the C host.
- Put the current level and active viking in a small header; keep the menu body
  short and readable at 720p and handheld scale.
- Animate only panel/selection opacity and a small cursor nudge. No blur,
  expensive shader, or per-frame texture allocation.
- Controller-first navigation: D-pad/stick, A confirm, B back, +/Start toggle.
  Selection wraps and all actions are edge-triggered.

Initial root menu contract:

| Index | Label | Action ID | Notes |
|---:|---|---:|---|
| 0 | CONTINUAR | 1 | Close overlay and resume guest |
| 1 | INVENTARIO | 2 | Hand off to host inventory UI |
| 2 | TROCAR VIKING | 3 | Cycle active character |
| 3 | MUSICA | 4 | Toggle music; overlay stays open |
| 4 | TELA WIDESCREEN | 5 | Toggle presentation policy; overlay stays open |
| 5 | REINICIAR CHECKPOINT | 6 | Host validates checkpoint support before acting |
| 6 | VOLTAR AO TITULO | 7 | Host performs the transition |

Rust reports intent only. The C/SDL host must validate and execute each action;
unsupported actions must be disabled or visibly marked rather than pretending
to work. Checkpoint restart and return-to-title need explicit host lifecycle
support.

## C/Rust boundary

- C owns SDL events, normalized controller button edges, guest pause/resume,
  audio device state, PPU settings, and every draw call.
- Rust owns menu-open state, selection, wraparound navigation, toggle state,
  and edge-triggered action IDs.
- C renders with existing pixel font, SDL rectangle primitives, and loaded UI
  textures. No second renderer or UI framework enters the frame loop.
- Send button-down edges, not held-frame repeats. While the overlay is open,
  stop guest frame advancement but keep the host audio callback alive.

## Build status

The Switch Makefile currently builds C/C++ with devkitA64 and has no Rust build
step. This crate is intentionally not wired into the NRO yet. First validate a
host test build, then validate the installed Rust target and static-library ABI
with the project's devkitA64 linker. Do not replace the existing C overlay
until that integration passes.

Rust documents a Tier 3 Switch target; availability and required core artifacts
depend on the installed toolchain:
https://doc.rust-lang.org/rustc/platform-support/aarch64-nintendo-switch-freestanding.html

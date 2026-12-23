# LV2 Switch — SNESRecomp widescreen adapter

This change adds a small, compile-time-selectable adapter for the SNESRecomp
PPU used by the Switch runtime.

## Output geometry

| Mode | Framebuffer | PPU extra space | Pitch (32-bit pixels) | Allocation |
|---|---:|---:|---:|---:|
| Widescreen (default) | 342×224 | 43 px per side | 1368 bytes | 306,432 bytes |
| Native fallback | 256×224 | 0 px | 1024 bytes | 229,376 bytes |

The 342-pixel width is the SNESRecomp desktop host's 4:3 pixel-aspect
widescreen geometry: 256 × 4/3, rounded to an even width. It is not a
stretch of the original 256-pixel image. The PPU receives 43 additional
columns on each side.

## Integration point

Include `snes_widescreen.h` from the Switch runtime translation unit and
replace its direct per-frame PPU setup:

```c
PpuBeginDrawing(ppu, framebuffer, old_pitch, render_flags);
```

with:

```c
#include "snes_widescreen.h"

/* For each rendered frame: */
Lv2SnesVideoBeginFrame(ppu, framebuffer, render_flags);
```

Allocate the framebuffer using `Lv2SnesVideoBufferBytes()`. Create/update
the SDL streaming texture with `Lv2SnesVideoWidth()` ×
`Lv2SnesVideoHeight()`, and pass `Lv2SnesVideoPitchBytes()` to
`SDL_UpdateTexture`. Do not retain a 256-pixel pitch or texture width when
the PPU is rendering 342 columns.

To restore the original output without changing source, compile the runtime
with `-DLV2_SNES_NATIVE_256`. This also explicitly sets PPU extra space to
zero each frame.

## Scope and validation

The adapter wires the PPU's existing `PpuSetExtraSpace(Ppu*, uint16_t)`
capacity to the host framebuffer geometry. It does not stretch pixels or
change the guest's 256×224 coordinate system. It also does not make
game-specific promises about every background, HUD, sprite culling rule, or
fixed-width title screen: those require title-side policy and runtime testing.

The integration translation unit that owns the PPU, framebuffer allocation,
and SDL texture is not present in the public LV2 repository snapshot. This
commit therefore supplies the actual reusable Switch adapter, but the final
call-site replacement and Eden verification remain blocked until that local
runtime source is brought into the repository. No existing 256×224 path in
the public engine is changed.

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


## Background margin policy (follow-up)

The raw 342×224 expansion alone can expose circular VRAM tilemap reads in the
extra columns. SNESRecomp already provides a safer per-layer composition path:
`PpuSetWidescreenLayerRepeat(Ppu*, uint8_t)`. For a selected BG, the PPU first
renders that layer's authentic 256-pixel scanline in isolation, then fills
the side margins from the opposite edge of that same scanline. It does not
read the out-of-range tilemap columns to make the margin.

The Switch adapter now exposes:

```c
Lv2SnesVideoBeginFrame(ppu, framebuffer, render_flags);
Lv2SnesVideoSetRepeatLayers(ppu, 0x03); /* initial BG1 + BG2 experiment */
```

The mask uses bit 0=BG1, bit 1=BG2, bit 2=BG3, bit 3=BG4. Start with
BG1+BG2 only. Do not blindly use `0x0F`: a game may put HUD/status elements
on one of the other BGs, and repeating that layer can duplicate interface
art into the gutters. The correct mask must be confirmed against LV2's
actual layer composition in the ship and cave/dialogue scenes.

**Ordering is mandatory:** `PpuSetExtraSpace()` calls the upstream
`PpuResetLayerPolicies()`, which clears repeat/clamp/mirror bands. Therefore
call `Lv2SnesVideoSetRepeatLayers()` after `Lv2SnesVideoBeginFrame()`,
and reapply it every rendered frame. In native 256 mode the adapter forces
the repeat mask back to zero.

This is a safer first experiment than `WsShadowExtendEdges()`: it requires
no shadow capture or VRAM write hooks. It is still a composition policy, not
a universal LV2 solution; BG ownership and HUD placement must be inspected
before widening additional layers.


## Follow-up from Eden captures: cyclic repeat versus edge mirror

The Eden captures with BG1+BG2 cyclic repeat show that the PPU policy is
working and the unrelated-VRAM fragments are gone, but the gutters visibly
wrap the opposite end of each 256-pixel scanline into the margins. This
creates duplicated ship/terrain chunks at both sides. It is not a suitable
final composition.

The next controlled experiment should keep the same BG mask and switch only
the fill operation from cyclic repeat to edge mirror:

```c
Lv2SnesVideoBeginFrame(ppu, framebuffer, render_flags);
Lv2SnesVideoSetMirrorLayers(ppu, 0x03); /* BG1 + BG2 */
```

The upstream `PpuMergePaddedBackground` implementation confirms the
difference: repeat samples the opposite end of the 256-pixel scanline,
whereas mirror samples the nearest edge pixels (`sx=-x` on the left and
`sx=511-x` on the right). The center remains pixel-identical; only the
43-pixel gutters change. The helper clears the repeat mask first because
repeat wins if both repeat and mirror bits are set.

This is the next diagnostic, not yet the final LV2 art policy. If reflected
objects or terrain are visually obvious, the correct follow-up is a
game-specific bounded-world/elastic/anchor policy rather than enabling more
BG layers or stretching the complete frame.


## True expanded-world viewport (next implementation stage)

The fixed symmetric 43+43 view is only a centered probe. The upstream PPU
supports a bounded-world viewport through
`PpuSetWidescreenViewAnchor()` plus `PpuSetExtraSideSpace()`.

For a level with pixel width `world_width` and the guest's native camera
left edge `camera_x`, the host policy should derive:

```c
left_available  = max(0, camera_x);
right_available = max(0, world_width - (camera_x + 256));
left_margin  = min(left_available, 43);
right_margin = min(right_available, 43);
if (left_margin < 43)
    right_margin = min(right_available, right_margin + 43 - left_margin);
if (right_margin < 43)
    left_margin = min(left_available, left_margin + 43 - right_margin);
```

This uses one shared 86-pixel allowance, rather than independently allowing
43 pixels on each side. At the left level boundary it can expose up to 86
pixels to the right; at the right boundary it can expose them to the left.
In the middle of a sufficiently wide level it settles at 43+43. The viewport
origin moves with the live margins; the guest camera and gameplay coordinates
are not rewritten.

The adapter now exposes `Lv2SnesVideoSetWorldMargins(ppu,left,right)`.
It deliberately does NOT guess the margins: the integrated LV2 host must
supply the current guest camera position and actual level pixel width. Those
values are not available in the current public engine source, and the local
`snes_runtime.c` snapshot in the Library is an older 256x224 version with
`RT_EXTRA_SPACE=0`, not the currently deployed 342x224 build.

This is the key distinction between real expanded-world presentation and
cyclic edge fill. It also identifies the remaining game-specific work:
obtain the live camera/world bounds, then configure per-layer world clipping
for the actual BGs so VRAM ring-buffer columns outside the level are never
sampled. HUD layers remain centered and are configured separately.


## Important correction: real-world expansion is not global Repeat/Mirror

The global Repeat/Mirror helpers above are diagnostic fill policies. They are
not the final expanded-world renderer. They fold a rendered 256-pixel scanline
at the viewport edge and therefore duplicate authored geometry.

The upstream PPU provides per-layer, per-scanline authored-world policies:

- `PpuSetWidescreenLayerWorldMirrorBand()`: render genuine tilemap columns
  between the camera and the authored level boundary; reflect only when the
  sampled map coordinate exits the authored interval.
- `PpuSetWidescreenLayerWorldClipBand()`: suppress pixels outside a reference
  layer's authored room interval. On layer 4 it also clips guest OAM, except
  configured HUD slots.

The LV2 adapter now exposes opt-in wrappers for both. They deliberately
require the caller to supply the correct BG index, vertical band, world bounds,
and reference layer. Those cannot safely be guessed: parallax BGs can have
different scroll values and map widths, and the game may stage UI in offscreen
tilemap columns.

### Per-frame order

1. `Lv2SnesVideoBeginFrame()` (calls `PpuBeginDrawing` and
   `PpuSetExtraSpace`).
2. Publish dynamic left/right margins using `Lv2SnesVideoSetWorldMargins()`.
3. Configure each identified BG with `Lv2SnesVideoSetWorldMirrorBand()` or
   `Lv2SnesVideoSetWorldClipBand()`.
4. Run the guest frame and draw the PPU.

The wrappers do not change guest camera coordinates, player physics, or input.
The extra columns are sampled using the PPU's actual per-line scroll. This
reveals already-authored map content; it does not create new map data or make
the guest camera travel farther. The exact BG ownership, map bounds, and
scanline bands still need to be recovered from the current LV2 guest state.


## Upstream applicability constraint (verified against snapshot 953078c)

The WorldMirrorBand implementation explicitly documents that it applies to
the **Mode-1 policy-dispatched 4bpp/2bpp paths**, including big-tile and mosaic
variants, and requires `kPpuRenderFlags_NewRenderer`. Do not assume this
covers every SNES mode or every BG renderer. The WorldClipBand has its own
layer/reference constraints and must be checked against the active mode.

This means the first runtime experiment must verify the LV2 scene is actually
using the supported Mode-1 path and that the runtime passes
`kPpuRenderFlags_NewRenderer`. If either condition is false, these setters
may compile and appear configured without affecting the rendered pixels.

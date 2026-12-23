#ifndef LV2_SNES_WIDESCREEN_H
#define LV2_SNES_WIDESCREEN_H

/*
 * Switch-side video adapter for the SNESRecomp PPU.
 *
 * Call Lv2SnesVideoBeginFrame() for every rendered frame instead of calling
 * PpuBeginDrawing() directly. The PPU pitch is expressed in bytes, matching
 * the SNESRecomp desktop host (32-bit output pixels).
 *
 * Default: 342x224 output, with 43 extra columns on each side.
 * Define LV2_SNES_NATIVE_256 to retain the original 256x224 output.
 *
 * Background margin policies are opt-in: after BeginFrame, call
 * Lv2SnesVideoSetRepeatLayers() with the BG bitmask to fill margins by
 * repeating each selected layer's authentic 256-pixel scanline. Bits 0..3
 * select BG1..BG4. Keep HUD-bearing layers out of this mask.
 */

#include <stddef.h>
#include <stdint.h>

#include "snes/ppu.h"

enum {
    LV2_SNES_NATIVE_WIDTH = 256,
    LV2_SNES_FRAME_HEIGHT = 224,
    LV2_SNES_WIDE_WIDTH = 342,
    LV2_SNES_WIDE_EXTRA = (LV2_SNES_WIDE_WIDTH - LV2_SNES_NATIVE_WIDTH) / 2,
    LV2_SNES_OUTPUT_BPP = 4
};

static inline int Lv2SnesVideoWidth(void)
{
#ifdef LV2_SNES_NATIVE_256
    return LV2_SNES_NATIVE_WIDTH;
#else
    return LV2_SNES_WIDE_WIDTH;
#endif
}

static inline int Lv2SnesVideoHeight(void)
{
    return LV2_SNES_FRAME_HEIGHT;
}

static inline size_t Lv2SnesVideoPitchBytes(void)
{
    return (size_t)Lv2SnesVideoWidth() * LV2_SNES_OUTPUT_BPP;
}

static inline size_t Lv2SnesVideoBufferBytes(void)
{
    return Lv2SnesVideoPitchBytes() * (size_t)Lv2SnesVideoHeight();
}

/*
 * This must run once per frame, immediately around the PPU draw setup.
 * PpuBeginDrawing receives a byte pitch; PpuSetExtraSpace receives the
 * symmetric margin in pixels per side. The explicit zero in native mode
 * prevents a previous frame/configuration from leaving the PPU widened.
 */
static inline void Lv2SnesVideoBeginFrame(Ppu *ppu, uint8_t *pixels,
                                          uint32_t render_flags)
{
    PpuBeginDrawing(ppu, pixels, Lv2SnesVideoPitchBytes(), render_flags);
#ifdef LV2_SNES_NATIVE_256
    PpuSetExtraSpace(ppu, 0);
#else
    PpuSetExtraSpace(ppu, LV2_SNES_WIDE_EXTRA);
#endif
}

/*
 * Selectively fill side margins from an isolated native-width BG scanline.
 * This avoids sampling unrelated VRAM columns outside the guest tilemap.
 * PpuSetExtraSpace resets all layer policies, so call this AFTER
 * Lv2SnesVideoBeginFrame() on every frame. Bit 0=BG1, bit 1=BG2,
 * bit 2=BG3, bit 3=BG4. A zero mask leaves all layers on native PPU policy.
 *
 * Start conservatively with BG1|BG2 (0x03); do not enable all four layers
 * until confirming which layers carry HUD/status elements in the game.
 */
static inline void Lv2SnesVideoSetRepeatLayers(Ppu *ppu, uint8_t bg_mask)
{
#ifdef LV2_SNES_NATIVE_256
    (void)bg_mask;
    PpuSetWidescreenLayerRepeat(ppu, 0);
#else
    PpuSetWidescreenLayerRepeat(ppu, (uint8_t)(bg_mask & 0x0F));
#endif
}

/*
 * Alternative to cyclic repeat: reflect the nearest edge pixels of each
 * selected BG into the gutters. This avoids wrapping the opposite edge of
 * the full 256-pixel scanline into the margins. Clears repeat first because
 * repeat takes precedence if both policies are enabled.
 */
static inline void Lv2SnesVideoSetMirrorLayers(Ppu *ppu, uint8_t bg_mask)
{
    PpuSetWidescreenLayerRepeat(ppu, 0);
#ifdef LV2_SNES_NATIVE_256
    (void)bg_mask;
    PpuSetWidescreenLayerMirror(ppu, 0);
#else
    PpuSetWidescreenLayerMirror(ppu, (uint8_t)(bg_mask & 0x0F));
#endif
}


/*
 * Publish live world margins for a bounded level.
 *
 * world_left_px/world_right_px are the number of real world pixels available
 * immediately before native screen x=0 and after native screen x=255.
 * The two margins share the full 86-pixel allowance (2 * 43), allowing the
 * viewport origin to slide at level boundaries instead of wasting half the
 * expansion as a black bar.
 *
 * The caller MUST derive these values from the game's actual camera position
 * and level pixel width; do not pass guessed values or static 43/43 at edges.
 * Call after Lv2SnesVideoBeginFrame() every frame.
 */
static inline void Lv2SnesVideoSetWorldMargins(Ppu *ppu,
                                               int world_left_px,
                                               int world_right_px)
{
#ifdef LV2_SNES_NATIVE_256
    (void)world_left_px;
    (void)world_right_px;
    PpuSetWidescreenViewAnchor(ppu, false);
    PpuSetExtraSideSpace(ppu, 0, 0, 0);
#else
    PpuSetWidescreenViewAnchor(ppu, true);
    PpuSetExtraSideSpace(ppu, world_left_px, world_right_px, 0);
#endif
}


/*
 * Apply the authored-world boundary to one BG. Unlike Repeat/Mirror, this
 * leaves genuine tilemap columns between the camera and the level edge
 * untouched; it only reflects pixels after the tilemap's real world bounds.
 *
 * layer is the PPU BG index (0..3), y0/y1 are scanlines [y0,y1), and
 * world_left_px/world_right_px are the level's horizontal bounds in the
 * coordinate space used by that BG's PPU scroll. These values MUST be
 * measured from the game's actual map/scroll state. Do not assume all BGs
 * share the same scroll or map width.
 *
 * Call after Lv2SnesVideoBeginFrame() every frame. Requires
 * kPpuRenderFlags_NewRenderer and currently applies only to the upstream
 * Mode-1 policy-dispatched 4bpp/2bpp BG paths (including big-tile/mosaic).
 * It is NOT a universal policy for every SNES video mode. This does not move
 * the guest camera or change game logic.
 */
static inline void Lv2SnesVideoSetWorldMirrorBand(
    Ppu *ppu, uint8_t layer, uint8_t y0, uint8_t y1,
    uint16_t world_left_px, uint16_t world_right_px)
{
#ifdef LV2_SNES_NATIVE_256
    (void)layer; (void)y0; (void)y1;
    (void)world_left_px; (void)world_right_px;
#else
    PpuSetWidescreenLayerWorldMirrorBand(
        ppu, layer, y0, y1, world_left_px, world_right_px);
#endif
}

/*
 * Clip a scrolling layer (or guest OBJ layer 4) to another BG's authored
 * room bounds. reference_layer is 0..3 and supplies the actual per-line PPU
 * scroll. For layer 4 this also clips guest OAM, except explicitly selected
 * HUD slots in the upstream implementation.
 *
 * Use this for object canvases/sprites that must not leak into VRAM ring-buffer
 * columns. It is not a substitute for identifying the correct reference BG.
 */
static inline void Lv2SnesVideoSetWorldClipBand(
    Ppu *ppu, uint8_t layer, uint8_t y0, uint8_t y1,
    uint8_t reference_layer, uint16_t world_left_px, uint16_t world_right_px)
{
#ifdef LV2_SNES_NATIVE_256
    (void)layer; (void)y0; (void)y1; (void)reference_layer;
    (void)world_left_px; (void)world_right_px;
#else
    PpuSetWidescreenLayerWorldClipBand(
        ppu, layer, y0, y1, reference_layer,
        world_left_px, world_right_px);
#endif
}

#endif /* LV2_SNES_WIDESCREEN_H */

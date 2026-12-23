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

#endif /* LV2_SNES_WIDESCREEN_H */

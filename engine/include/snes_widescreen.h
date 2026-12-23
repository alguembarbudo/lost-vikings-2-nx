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

#endif /* LV2_SNES_WIDESCREEN_H */

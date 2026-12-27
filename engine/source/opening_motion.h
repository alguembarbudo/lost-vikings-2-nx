#ifndef LV2_OPENING_MOTION_H
#define LV2_OPENING_MOTION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Return the vertical offset, in output pixels, for the independently rendered
 * ship layer. Apply this only to the ship destination rectangle; the ocean,
 * foam and background parallax must use their own transforms.
 *
 * elapsed_ms is relative to the start of the opening scene. amplitude_px is
 * the peak displacement from the resting position. period_ms is one complete
 * rise-and-fall cycle.
 */
int lv_opening_ship_bob_offset(uint32_t elapsed_ms,
                               int amplitude_px,
                               uint32_t period_ms);

#ifdef __cplusplus
}
#endif

#endif

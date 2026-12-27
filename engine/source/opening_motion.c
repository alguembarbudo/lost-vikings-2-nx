#include "opening_motion.h"

#include <math.h>

#define LV_OPENING_TWO_PI 6.28318530717958647692

int lv_opening_ship_bob_offset(uint32_t elapsed_ms,
                               int amplitude_px,
                               uint32_t period_ms)
{
    double phase;
    uint32_t phase_ms;

    if (amplitude_px <= 0 || period_ms == 0)
        return 0;

    phase_ms = elapsed_ms % period_ms;
    phase = LV_OPENING_TWO_PI * (double)phase_ms / (double)period_ms;

    /*
     * A sinusoidal cycle gives a slow, eased reversal at the crest and trough.
     * The caller translates only the ship layer, so waterline motion remains
     * independent and can continue travelling beneath the hull.
     */
    return (int)lround(sin(phase) * (double)amplitude_px);
}

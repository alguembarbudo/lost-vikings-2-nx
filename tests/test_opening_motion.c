#include "opening_motion.h"

#include <assert.h>
#include <stdio.h>

static void test_invalid_parameters_are_stationary(void)
{
    assert(lv_opening_ship_bob_offset(100, 0, 2400) == 0);
    assert(lv_opening_ship_bob_offset(100, -8, 2400) == 0);
    assert(lv_opening_ship_bob_offset(100, 8, 0) == 0);
}

static void test_cycle_landmarks(void)
{
    const uint32_t period = 2400;
    const int amplitude = 8;

    assert(lv_opening_ship_bob_offset(0, amplitude, period) == 0);
    assert(lv_opening_ship_bob_offset(period / 4, amplitude, period) == amplitude);
    assert(lv_opening_ship_bob_offset(period / 2, amplitude, period) == 0);
    assert(lv_opening_ship_bob_offset((period * 3) / 4, amplitude, period) == -amplitude);
    assert(lv_opening_ship_bob_offset(period, amplitude, period) == 0);
}

static void test_periodicity_and_bounds(void)
{
    const uint32_t period = 2400;
    const int amplitude = 7;
    uint32_t t;

    for (t = 0; t <= period * 3; t += 7) {
        int offset = lv_opening_ship_bob_offset(t, amplitude, period);
        int repeated = lv_opening_ship_bob_offset(t + period, amplitude, period);

        assert(offset >= -amplitude);
        assert(offset <= amplitude);
        assert(offset == repeated);
    }
}

static void test_different_period_and_amplitude(void)
{
    assert(lv_opening_ship_bob_offset(500, 4, 2000) > 0);
    assert(lv_opening_ship_bob_offset(500, 10, 2000) >
           lv_opening_ship_bob_offset(500, 4, 2000));
    assert(lv_opening_ship_bob_offset(1500, 6, 2000) < 0);
}

int main(void)
{
    test_invalid_parameters_are_stationary();
    test_cycle_landmarks();
    test_periodicity_and_bounds();
    test_different_period_and_amplitude();
    puts("opening motion host tests: OK");
    return 0;
}

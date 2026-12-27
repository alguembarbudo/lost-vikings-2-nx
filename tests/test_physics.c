#include "physics.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>

static void test_tile_bounds(void)
{
    const uint16_t attrs[] = {0x01, 0x30, 0x00, 0x31};
    assert(lv_physics_attr_at(attrs, 2, 2, 0, 0) == 0x01);
    assert(lv_physics_attr_at(attrs, 2, 2, 1, 0) == 0x30);
    assert(lv_physics_attr_at(attrs, 2, 2, -1, 0) == 0);
    assert(lv_physics_attr_at(attrs, 2, 2, 2, 1) == 0);
    assert(lv_physics_attr_at(NULL, 2, 2, 0, 0) == 0);
}

static void test_flat_and_ramp_surfaces(void)
{
    const uint16_t attrs[] = {0x01, 0x30, 0x00, 0x31};
    assert(lv_physics_highest_surface(attrs, 2, 2, 16, 2, 0, 15) == 0);
    assert(lv_physics_highest_surface(attrs, 2, 2, 16, 2, 0, 16) == 0);
    assert(lv_physics_highest_surface(attrs, 2, 2, 16, 20, 0, 16) == 5);
    assert(lv_physics_highest_surface(attrs, 2, 2, 16, 20, 16, 31) == 28);
    assert(lv_physics_highest_surface(attrs, 2, 2, 8, 2, 0, 16) == INT_MAX);
}

static void test_spawn_floor_and_fallback(void)
{
    const uint16_t attrs[] = {
        0, 0,
        0x01, 0,
        0x01, 0x31,
        0, 0
    };
    assert(lv_physics_floor_spawn_y(attrs, 2, 4, 16, 64, 4, 20) == 12);
    /* No floor below the midpoint: search upward and use the ramp height. */
    assert(lv_physics_floor_spawn_y(attrs, 2, 4, 16, 64, 20, 20) == 24);
    assert(lv_physics_floor_spawn_y(attrs, 2, 4, 8, 64, 4, 20) == 32);
    assert(lv_physics_floor_spawn_y(NULL, 2, 4, 16, 64, 4, 20) == 32);
}

static void test_distance_squared_overflow(void)
{
    assert(lv_physics_distance_squared(3, 4) == UINT64_C(25));
    assert(lv_physics_distance_squared(24, 32) == UINT64_C(1600));
    assert(lv_physics_distance_squared(65535, 65535) == UINT64_C(8589672450));
    assert(lv_physics_distance_squared(INT_MIN, 0) == (UINT64_C(1) << 62));
    assert(lv_physics_distance_squared(INT_MIN, INT_MIN) == (UINT64_C(1) << 63));
    assert(lv_physics_distance_squared(0, INT_MIN) == (UINT64_C(1) << 62));
    assert(lv_physics_distance_squared(INT_MAX, 0) ==
           UINT64_C(4611686014132420609));
    assert(lv_physics_distance_squared(INT_MAX, INT_MAX) ==
           UINT64_C(9223372028264841218));
    assert(lv_physics_distance_squared(INT_MIN, INT_MAX) ==
           UINT64_C(9223372032559808513));
    assert(lv_physics_distance_squared(-3, -4) == UINT64_C(25));
    assert(lv_physics_distance_squared(-3, 4) == UINT64_C(25));
    /* Runtime limits: interaction is < 1600, sprite stacking is < 16. */
    assert(lv_physics_distance_squared(-39, 0) < UINT64_C(1600));
    assert(lv_physics_distance_squared(-24, -32) == UINT64_C(1600));
    assert(lv_physics_distance_squared(3, 2) < UINT64_C(16));
    assert(lv_physics_distance_squared(0, -4) == UINT64_C(16));
}

int main(void)
{
    test_tile_bounds();
    test_flat_and_ramp_surfaces();
    test_spawn_floor_and_fallback();
    test_distance_squared_overflow();
    puts("physics host tests: OK");
    return 0;
}

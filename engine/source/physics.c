#include "physics.h"

#include <limits.h>

uint64_t lv_physics_distance_squared(int dx, int dy)
{
    int64_t x = dx;
    int64_t y = dy;
    uint64_t abs_x = (uint64_t)(x < 0 ? -x : x);
    uint64_t abs_y = (uint64_t)(y < 0 ? -y : y);

    return abs_x * abs_x + abs_y * abs_y;
}

static const uint8_t HEIGHT_EMPTY[16] =
    {32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32};
static const uint8_t HEIGHT_FLAT[16] =
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t HEIGHT_RAMP22_DOWN_A[16] =
    {1, 1, 2, 2, 3, 3, 4, 5, 5, 5, 6, 6, 7, 7, 8, 8};
static const uint8_t HEIGHT_RAMP22_DOWN_B[16] =
    {9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16};
static const uint8_t HEIGHT_RAMP45_DOWN[16] =
    {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint8_t HEIGHT_RAMP45_UP[16] =
    {16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
static const uint8_t HEIGHT_RAMP22_UP_A[16] =
    {16, 16, 15, 15, 14, 14, 13, 13, 12, 12, 11, 11, 10, 10, 9, 9};
static const uint8_t HEIGHT_RAMP22_UP_B[16] =
    {8, 8, 7, 7, 6, 6, 5, 5, 4, 4, 3, 3, 2, 2, 1, 1};

static const uint8_t *heightmap_for(int attr)
{
    switch (attr) {
    case 0x01: return HEIGHT_FLAT;
    case 0x32: return HEIGHT_RAMP22_DOWN_A;
    case 0x33: return HEIGHT_RAMP22_DOWN_B;
    case 0x30: return HEIGHT_RAMP45_DOWN;
    case 0x31: return HEIGHT_RAMP45_UP;
    case 0x35: return HEIGHT_RAMP22_UP_A;
    case 0x34: return HEIGHT_RAMP22_UP_B;
    default:   return HEIGHT_EMPTY;
    }
}

int lv_physics_attr_at(const uint16_t *attrs, int map_w, int map_h, int tx, int ty)
{
    if (!attrs || tx < 0 || ty < 0 || tx >= map_w || ty >= map_h)
        return 0;
    return attrs[ty * map_w + tx];
}

int lv_physics_highest_surface(const uint16_t *attrs, int map_w, int map_h,
                               int tile_px, int px, int y0, int y1)
{
    int tx, hx, ty, best = INT_MAX;

    if (tile_px != 16 || y1 < y0)
        return best;
    tx = px >> 4;
    hx = px & 15;
    for (ty = y0 >> 4; ty <= (y1 >> 4); ty++) {
        int attr = lv_physics_attr_at(attrs, map_w, map_h, tx, ty);
        const uint8_t *hm;
        int surface;
        if (!attr)
            continue;
        hm = heightmap_for(attr);
        surface = (ty << 4) + hm[hx];
        if (surface < best)
            best = surface;
    }
    return best;
}

int lv_physics_floor_spawn_y(const uint16_t *attrs, int map_w, int map_h,
                             int tile_px, int height, int center_x, int player_h)
{
    int ty, found = -1;

    if (tile_px != 16 || !attrs)
        return height / 2;
    for (ty = map_h / 2; ty < map_h; ty++) {
        int attr = lv_physics_attr_at(attrs, map_w, map_h, center_x >> 4, ty);
        if (attr && heightmap_for(attr) != HEIGHT_EMPTY) {
            found = ty;
            break;
        }
    }
    if (found < 0) {
        for (ty = map_h / 2 - 1; ty >= 0; ty--) {
            int attr = lv_physics_attr_at(attrs, map_w, map_h, center_x >> 4, ty);
            if (attr && heightmap_for(attr) != HEIGHT_EMPTY) {
                found = ty;
                break;
            }
        }
    }
    if (found < 0)
        return height / 2;
    return (found << 4) + heightmap_for(
        lv_physics_attr_at(attrs, map_w, map_h, center_x >> 4, found))[center_x & 15] - player_h;
}

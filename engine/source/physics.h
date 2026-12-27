#ifndef LV2_PHYSICS_H
#define LV2_PHYSICS_H

#include <stdint.h>

int lv_physics_attr_at(const uint16_t *attrs, int map_w, int map_h, int tx, int ty);
uint64_t lv_physics_distance_squared(int dx, int dy);
int lv_physics_highest_surface(const uint16_t *attrs, int map_w, int map_h,
                               int tile_px, int px, int y0, int y1);
int lv_physics_floor_spawn_y(const uint16_t *attrs, int map_w, int map_h,
                             int tile_px, int height, int center_x, int player_h);

#endif

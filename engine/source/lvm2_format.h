#ifndef LV2_LVM2_FORMAT_H
#define LV2_LVM2_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LV2_LVM2_OK = 0,
    LV2_LVM2_INVALID_HEADER,
    LV2_LVM2_INVALID_BPP,
    LV2_LVM2_INVALID_RESERVED,
    LV2_LVM2_INVALID_PALETTE_INDEX,
    LV2_LVM2_INCONSISTENT_DIMENSIONS,
    LV2_LVM2_RENDER_SIZE_OVERFLOW,
    LV2_LVM2_SIZE_OVERFLOW,
    LV2_LVM2_TRUNCATED_PAYLOAD,
    LV2_LVM2_TOO_MANY_OBJECTS,
    LV2_LVM2_TRUNCATED_OBJECT_TABLE,
    LV2_LVM2_TRAILING_DATA
} Lv2Lvm2Result;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t tile_px;
    uint16_t map_w;
    uint16_t map_h;
    uint16_t tile_count;
    uint16_t colors;
    uint16_t bg_w;
    uint16_t bg_h;
    uint16_t object_count;
    uint8_t bpp;
    size_t palette_offset;
    size_t foreground_offset;
    size_t background_offset;
    size_t tiles_offset;
    size_t object_count_offset;
    size_t object_data_offset;
    size_t expected_size;
} Lv2Lvm2View;

/* Validates the complete LVM2 payload and returns its checked section offsets. */
Lv2Lvm2Result lv2_lvm2_parse(const uint8_t *data, size_t size,
                             Lv2Lvm2View *view);
const char *lv2_lvm2_result_string(Lv2Lvm2Result result);

#ifdef __cplusplus
}
#endif

#endif

#include "lvm2_format.h"

#include <limits.h>
#include <string.h>

#define LV2_LVM2_MAX_OBJECTS 512u
#define LV2_LVM2_OBJECT_BYTES 14u

#ifndef LV2_LVM2_ALLOCATION_LIMIT
#define LV2_LVM2_ALLOCATION_LIMIT SIZE_MAX
#endif

static uint16_t read_u16(const uint8_t *data, size_t offset)
{
    return (uint16_t)((uint16_t)data[offset] |
                      ((uint16_t)data[offset + 1] << 8));
}

static int add_product(size_t *total, size_t left, size_t right)
{
    size_t amount;

    if (left != 0 && right > SIZE_MAX / left)
        return 0;
    amount = left * right;
    if (amount > SIZE_MAX - *total)
        return 0;
    *total += amount;
    return 1;
}

static int product_fits(size_t left, size_t right)
{
    return left == 0 || right <= LV2_LVM2_ALLOCATION_LIMIT / left;
}

Lv2Lvm2Result lv2_lvm2_parse(const uint8_t *data, size_t size,
                             Lv2Lvm2View *view)
{
    Lv2Lvm2View parsed;
    size_t need = 24;
    size_t tile_area;
    size_t pixel_count;
    size_t map_cell_count;

    if (!data || !view || size < 24 || memcmp(data, "LVM2", 4) != 0)
        return LV2_LVM2_INVALID_HEADER;

    memset(&parsed, 0, sizeof(parsed));
    parsed.width = read_u16(data, 4);
    parsed.height = read_u16(data, 6);
    parsed.tile_px = read_u16(data, 8);
    parsed.map_w = read_u16(data, 10);
    parsed.map_h = read_u16(data, 12);
    parsed.tile_count = read_u16(data, 14);
    parsed.colors = read_u16(data, 16);
    parsed.bg_w = read_u16(data, 18);
    parsed.bg_h = read_u16(data, 20);
    parsed.bpp = data[22];

    if (parsed.bpp != 4 && parsed.bpp != 8)
        return LV2_LVM2_INVALID_BPP;
    if (data[23] != 0)
        return LV2_LVM2_INVALID_RESERVED;

    if (parsed.colors > 256 || parsed.tile_px == 0 ||
        parsed.map_w == 0 || parsed.map_h == 0 ||
        parsed.width != (uint32_t)parsed.map_w * parsed.tile_px ||
        parsed.height != (uint32_t)parsed.map_h * parsed.tile_px)
        return LV2_LVM2_INCONSISTENT_DIMENSIONS;

    /*
     * build_level_texture() uses signed int for pixel offsets and allocates
     * one RGBA32 pixel plus one uint16_t attribute per map cell. Keep the
     * indexable pixel count in range and both byte counts representable by
     * size_t (the latter also matters on 32-bit builds).
     */
    pixel_count = (size_t)parsed.width * parsed.height;
    map_cell_count = (size_t)parsed.map_w * parsed.map_h;
    if (pixel_count > INT_MAX ||
        !product_fits(pixel_count, sizeof(uint32_t)) ||
        !product_fits(map_cell_count, sizeof(uint16_t)))
        return LV2_LVM2_SIZE_OVERFLOW;

    parsed.palette_offset = 24;
    if (!add_product(&need, parsed.colors, 3))
        return LV2_LVM2_SIZE_OVERFLOW;

    parsed.foreground_offset = need;
    if (!add_product(&need, (size_t)parsed.map_w * parsed.map_h, 2))
        return LV2_LVM2_SIZE_OVERFLOW;

    parsed.background_offset = need;
    if (!add_product(&need, (size_t)parsed.bg_w * parsed.bg_h, 2))
        return LV2_LVM2_SIZE_OVERFLOW;

    parsed.tiles_offset = need;
    tile_area = (size_t)parsed.tile_px * parsed.tile_px;
    if (!add_product(&need, parsed.tile_count, tile_area))
        return LV2_LVM2_SIZE_OVERFLOW;

    /* Every section up to here must be in the file before tiles are scanned. */
    if (size < need)
        return LV2_LVM2_TRUNCATED_PAYLOAD;

    {
        size_t i;
        for (i = parsed.tiles_offset; i < need; i++) {
            if (data[i] != 0 && data[i] >= parsed.colors)
                return LV2_LVM2_INVALID_PALETTE_INDEX;
        }
    }

    parsed.object_count_offset = need;
    if (need > SIZE_MAX - 2)
        return LV2_LVM2_SIZE_OVERFLOW;
    if (size < need + 2)
        return LV2_LVM2_TRUNCATED_PAYLOAD;

    parsed.object_count = read_u16(data, need);
    if (parsed.object_count > LV2_LVM2_MAX_OBJECTS)
        return LV2_LVM2_TOO_MANY_OBJECTS;

    parsed.object_data_offset = need + 2;
    if ((size_t)parsed.object_count >
        (SIZE_MAX - parsed.object_data_offset) / LV2_LVM2_OBJECT_BYTES)
        return LV2_LVM2_SIZE_OVERFLOW;
    parsed.expected_size = parsed.object_data_offset +
                           (size_t)parsed.object_count * LV2_LVM2_OBJECT_BYTES;

    if (size < parsed.expected_size)
        return LV2_LVM2_TRUNCATED_OBJECT_TABLE;
    if (size > parsed.expected_size)
        return LV2_LVM2_TRAILING_DATA;

    *view = parsed;
    return LV2_LVM2_OK;
}

const char *lv2_lvm2_result_string(Lv2Lvm2Result result)
{
    switch (result) {
    case LV2_LVM2_OK: return "ok";
    case LV2_LVM2_INVALID_HEADER: return "invalid LVM2 header";
    case LV2_LVM2_INVALID_BPP: return "invalid LVM2 bpp";
    case LV2_LVM2_INVALID_RESERVED: return "invalid LVM2 reserved byte";
    case LV2_LVM2_INVALID_PALETTE_INDEX: return "invalid LVM2 tile palette index";
    case LV2_LVM2_INCONSISTENT_DIMENSIONS: return "inconsistent LVM2 dimensions";
    case LV2_LVM2_SIZE_OVERFLOW: return "LVM2 size overflow";
    case LV2_LVM2_TRUNCATED_PAYLOAD: return "truncated LVM2 payload";
    case LV2_LVM2_TOO_MANY_OBJECTS: return "too many LVM2 objects";
    case LV2_LVM2_TRUNCATED_OBJECT_TABLE: return "truncated LVM2 object table";
    case LV2_LVM2_TRAILING_DATA: return "unexpected trailing LVM2 data";
    default: return "unknown LVM2 error";
    }
}

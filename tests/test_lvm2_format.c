#include "lvm2_format.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static size_t make_lvm2(uint8_t *out, uint8_t bpp, uint8_t reserved,
                        uint16_t object_count, size_t object_bytes,
                        size_t trailing_bytes)
{
    size_t offset = 24;
    size_t total = 24 + 3 + 2 + 64 + 2 + object_bytes + trailing_bytes;

    memset(out, 0, total);
    memcpy(out, "LVM2", 4);
    out[4] = 8;  /* width */
    out[6] = 8;  /* height */
    out[8] = 8;  /* tile_px */
    out[10] = 1; /* map_w */
    out[12] = 1; /* map_h */
    out[14] = 1; /* tile_count */
    out[16] = 1; /* colors */
    out[22] = bpp;
    out[23] = reserved;

    offset += 3; /* RGB palette */
    offset += 2; /* foreground map */
    offset += 64; /* one 8x8 tile */
    out[offset] = (uint8_t)object_count;
    out[offset + 1] = (uint8_t)(object_count >> 8);
    offset += 2;
    offset += object_bytes;
    offset += trailing_bytes;
    return total;
}

static void test_valid_depths_and_offsets(void)
{
    uint8_t bytes[24 + 3 + 2 + 64 + 2];
    Lv2Lvm2View view;
    size_t size;

    size = make_lvm2(bytes, 4, 0, 0, 0, 0);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_OK);
    assert(view.bpp == 4);
    assert(view.palette_offset == 24);
    assert(view.foreground_offset == 27);
    assert(view.background_offset == 29);
    assert(view.tiles_offset == 29);
    assert(view.object_count_offset == size - 2);
    assert(view.object_data_offset == size);
    assert(view.expected_size == size);

    size = make_lvm2(bytes, 8, 0, 0, 0, 0);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_OK);
    assert(view.bpp == 8);
}

static void test_bad_header_and_reserved(void)
{
    uint8_t bytes[24 + 3 + 2 + 64 + 2];
    Lv2Lvm2View view;
    size_t size = make_lvm2(bytes, 2, 0, 0, 0, 0);

    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_INVALID_BPP);
    size = make_lvm2(bytes, 8, 1, 0, 0, 0);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_INVALID_RESERVED);
    assert(lv2_lvm2_parse(NULL, 0, &view) == LV2_LVM2_INVALID_HEADER);
}

static void put_u16(uint8_t *bytes, size_t offset, uint16_t value)
{
    bytes[offset] = (uint8_t)value;
    bytes[offset + 1] = (uint8_t)(value >> 8);
}

static void test_palette_indices(void)
{
    uint8_t bytes[24 + 3 + 2 + 64 + 2];
    Lv2Lvm2View view;
    size_t size = make_lvm2(bytes, 8, 0, 0, 0, 0);

    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_OK);
    bytes[24 + 3 + 2] = 1; /* colors=1, so only transparent index 0 is valid */
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_INVALID_PALETTE_INDEX);
}

static void test_renderer_size_limits(void)
{
    uint8_t bytes[24] = {0};
    Lv2Lvm2View view;

    memcpy(bytes, "LVM2", 4);
    put_u16(bytes, 4, 24000); /* width */
    put_u16(bytes, 6, 24000); /* height */
    put_u16(bytes, 8, 8);     /* tile_px */
    put_u16(bytes, 10, 3000); /* map_w */
    put_u16(bytes, 12, 3000); /* map_h */
    bytes[22] = 8;
    assert(lv2_lvm2_parse(bytes, sizeof(bytes), &view) ==
           LV2_LVM2_RENDER_SIZE_OVERFLOW);

    memset(bytes, 0, sizeof(bytes));
    memcpy(bytes, "LVM2", 4);
    put_u16(bytes, 4, 46341);
    put_u16(bytes, 6, 46341);
    put_u16(bytes, 8, 46341);
    put_u16(bytes, 10, 1);
    put_u16(bytes, 12, 1);
    bytes[22] = 8;
    assert(lv2_lvm2_parse(bytes, sizeof(bytes), &view) ==
           LV2_LVM2_RENDER_SIZE_OVERFLOW);
}

static void test_truncation_trailing_and_object_limit(void)
{
    uint8_t bytes[24 + 3 + 2 + 64 + 2 + 512 * 14 + 1];
    Lv2Lvm2View view;
    size_t size;

    size = make_lvm2(bytes, 8, 0, 0, 0, 0);
    assert(lv2_lvm2_parse(bytes, size - 1, &view) == LV2_LVM2_TRUNCATED_PAYLOAD);

    size = make_lvm2(bytes, 8, 0, 1, 0, 0);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_TRUNCATED_OBJECT_TABLE);

    size = make_lvm2(bytes, 8, 0, 1, 14, 0);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_OK);
    assert(view.object_count == 1);
    assert(view.expected_size == size);

    size = make_lvm2(bytes, 8, 0, 0, 0, 1);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_TRAILING_DATA);

    size = make_lvm2(bytes, 8, 0, 513, 0, 0);
    assert(lv2_lvm2_parse(bytes, size, &view) == LV2_LVM2_TOO_MANY_OBJECTS);
}

int main(void)
{
    test_valid_depths_and_offsets();
    test_bad_header_and_reserved();
    test_palette_indices();
    test_renderer_size_limits();
    test_truncation_trailing_and_object_limit();
    puts("LVM2 host tests: OK");
    return 0;
}

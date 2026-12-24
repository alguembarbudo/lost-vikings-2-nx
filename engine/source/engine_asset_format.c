#include "engine_asset_format.h"

#include <limits.h>
#include <string.h>

static uint16_t read_u16(const uint8_t *data, size_t offset)
{
    return (uint16_t)((uint16_t)data[offset] |
                      ((uint16_t)data[offset + 1] << 8));
}

static int multiply_size(size_t left, size_t right, size_t *result)
{
    if (left != 0 && right > SIZE_MAX / left)
        return 0;
    *result = left * right;
    return 1;
}

static Lv2EngineAssetResult validate_rgba_strip(const uint8_t *data,
                                                  size_t size,
                                                  const char magic[4],
                                                  int font_strip)
{
    uint16_t width, height, frames, reserved;
    size_t pixels, payload, expected;

    if (!data || size < 12 || memcmp(data, magic, 4) != 0)
        return LV2_ENGINE_ASSET_INVALID_HEADER;

    width = read_u16(data, 4);
    height = read_u16(data, 6);
    frames = read_u16(data, 8);
    reserved = read_u16(data, 10);

    if (reserved != 0)
        return LV2_ENGINE_ASSET_INVALID_RESERVED;
    if (width == 0 || height == 0 || frames == 0 ||
        (font_strip && (width != 8 || height != 8)) ||
        (!font_strip && (uint32_t)height * (uint32_t)frames > INT_MAX))
        return LV2_ENGINE_ASSET_INVALID_DIMENSIONS;

    if (!multiply_size(width, height, &pixels) ||
        !multiply_size(pixels, frames, &pixels) ||
        !multiply_size(pixels, 4, &payload) ||
        payload > SIZE_MAX - 12)
        return LV2_ENGINE_ASSET_SIZE_OVERFLOW;

    expected = 12 + payload;
    if (size < expected)
        return LV2_ENGINE_ASSET_TRUNCATED_PAYLOAD;
    if (size > expected)
        return LV2_ENGINE_ASSET_TRAILING_DATA;
    return LV2_ENGINE_ASSET_OK;
}

Lv2EngineAssetResult lv2_engine_validate_lsp2(const uint8_t *data, size_t size)
{
    return validate_rgba_strip(data, size, "LSP2", 0);
}

Lv2EngineAssetResult lv2_engine_validate_lft2(const uint8_t *data, size_t size)
{
    return validate_rgba_strip(data, size, "LFT2", 1);
}

Lv2EngineAssetResult lv2_engine_validate_txt2(const uint8_t *data, size_t size)
{
    uint16_t count;
    size_t offset = 6;
    unsigned int i;

    if (!data || size < 6 || memcmp(data, "TXT2", 4) != 0)
        return LV2_ENGINE_ASSET_INVALID_HEADER;

    count = read_u16(data, 4);
    for (i = 0; i < count; i++) {
        uint16_t text_size;

        if (offset > size || size - offset < 8)
            return LV2_ENGINE_ASSET_TRUNCATED_TEXT_HEADER;
        text_size = read_u16(data, offset + 6);
        offset += 8;
        if ((size_t)text_size > size - offset)
            return LV2_ENGINE_ASSET_TRUNCATED_TEXT;
        offset += text_size;
    }

    return offset == size ? LV2_ENGINE_ASSET_OK : LV2_ENGINE_ASSET_TRAILING_DATA;
}

const char *lv2_engine_asset_result_string(Lv2EngineAssetResult result)
{
    switch (result) {
    case LV2_ENGINE_ASSET_OK: return "ok";
    case LV2_ENGINE_ASSET_INVALID_HEADER: return "invalid engine asset header";
    case LV2_ENGINE_ASSET_INVALID_DIMENSIONS: return "invalid engine asset dimensions";
    case LV2_ENGINE_ASSET_INVALID_RESERVED: return "invalid engine asset reserved field";
    case LV2_ENGINE_ASSET_SIZE_OVERFLOW: return "engine asset size overflow";
    case LV2_ENGINE_ASSET_TRUNCATED_PAYLOAD: return "truncated RGBA asset payload";
    case LV2_ENGINE_ASSET_TRAILING_DATA: return "unexpected trailing engine asset data";
    case LV2_ENGINE_ASSET_TRUNCATED_TEXT_HEADER: return "truncated TXT2 record header";
    case LV2_ENGINE_ASSET_TRUNCATED_TEXT: return "truncated TXT2 text";
    default: return "unknown engine asset error";
    }
}

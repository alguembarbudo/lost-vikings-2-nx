#include "engine_asset_format.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put_u16(uint8_t *data, size_t offset, uint16_t value)
{
    data[offset] = (uint8_t)value;
    data[offset + 1] = (uint8_t)(value >> 8);
}

static void test_lsp2(void)
{
    uint8_t data[12 + 2 * 3 * 4 + 1] = {0};

    memcpy(data, "LSP2", 4);
    put_u16(data, 4, 2);
    put_u16(data, 6, 3);
    put_u16(data, 8, 1);
    assert(lv2_engine_validate_lsp2(data, sizeof(data) - 1) == LV2_ENGINE_ASSET_OK);
    assert(lv2_engine_validate_lsp2(data, sizeof(data)) == LV2_ENGINE_ASSET_TRAILING_DATA);
    assert(lv2_engine_validate_lsp2(data, sizeof(data) - 2) == LV2_ENGINE_ASSET_TRUNCATED_PAYLOAD);

    put_u16(data, 10, 1);
    assert(lv2_engine_validate_lsp2(data, sizeof(data) - 1) == LV2_ENGINE_ASSET_INVALID_RESERVED);
    put_u16(data, 10, 0);
    put_u16(data, 4, 0);
    assert(lv2_engine_validate_lsp2(data, sizeof(data) - 1) == LV2_ENGINE_ASSET_INVALID_DIMENSIONS);
    put_u16(data, 4, 1);
    put_u16(data, 6, UINT16_MAX);
    put_u16(data, 8, UINT16_MAX);
    assert(lv2_engine_validate_lsp2(data, sizeof(data) - 1) == LV2_ENGINE_ASSET_INVALID_DIMENSIONS);
    assert(lv2_engine_validate_lsp2(NULL, 0) == LV2_ENGINE_ASSET_INVALID_HEADER);
}

static void test_lft2(void)
{
    uint8_t data[12 + 8 * 8 * 4 + 1] = {0};

    memcpy(data, "LFT2", 4);
    put_u16(data, 4, 8);
    put_u16(data, 6, 8);
    put_u16(data, 8, 1);
    assert(lv2_engine_validate_lft2(data, sizeof(data) - 1) == LV2_ENGINE_ASSET_OK);
    assert(lv2_engine_validate_lft2(data, sizeof(data) - 2) == LV2_ENGINE_ASSET_TRUNCATED_PAYLOAD);
    assert(lv2_engine_validate_lft2(data, sizeof(data)) == LV2_ENGINE_ASSET_TRAILING_DATA);

    put_u16(data, 10, 1);
    assert(lv2_engine_validate_lft2(data, sizeof(data)) == LV2_ENGINE_ASSET_INVALID_RESERVED);
    put_u16(data, 10, 0);
    put_u16(data, 4, 16);
    assert(lv2_engine_validate_lft2(data, sizeof(data)) == LV2_ENGINE_ASSET_INVALID_DIMENSIONS);
}

static void test_txt2(void)
{
    uint8_t valid[6 + 8 + 3] = {0};
    uint8_t header_only[6 + 7] = {0};
    uint8_t short_text[6 + 8 + 2] = {0};
    uint8_t trailing[7] = {0};
    uint8_t empty[6] = {'T', 'X', 'T', '2', 0, 0};

    memcpy(valid, "TXT2", 4);
    put_u16(valid, 4, 1);
    put_u16(valid, 6, 7);
    put_u16(valid, 8, 8);
    put_u16(valid, 10, 9);
    put_u16(valid, 12, 3);
    memcpy(valid + 14, "abc", 3);
    assert(lv2_engine_validate_txt2(valid, sizeof(valid)) == LV2_ENGINE_ASSET_OK);
    assert(lv2_engine_validate_txt2(valid, sizeof(valid) - 1) == LV2_ENGINE_ASSET_TRUNCATED_TEXT);
    assert(lv2_engine_validate_txt2(valid, sizeof(valid) + 1) == LV2_ENGINE_ASSET_TRAILING_DATA);

    memcpy(header_only, "TXT2", 4);
    put_u16(header_only, 4, 1);
    assert(lv2_engine_validate_txt2(header_only, sizeof(header_only)) ==
           LV2_ENGINE_ASSET_TRUNCATED_TEXT_HEADER);

    memcpy(short_text, "TXT2", 4);
    put_u16(short_text, 4, 1);
    put_u16(short_text, 12, 3);
    assert(lv2_engine_validate_txt2(short_text, sizeof(short_text)) ==
           LV2_ENGINE_ASSET_TRUNCATED_TEXT);

    assert(lv2_engine_validate_txt2(empty, sizeof(empty)) == LV2_ENGINE_ASSET_OK);
    memcpy(trailing, "TXT2", 4);
    assert(lv2_engine_validate_txt2(trailing, sizeof(trailing)) ==
           LV2_ENGINE_ASSET_TRAILING_DATA);
    assert(lv2_engine_validate_txt2(NULL, 0) == LV2_ENGINE_ASSET_INVALID_HEADER);
}

int main(void)
{
    test_lsp2();
    test_lft2();
    test_txt2();
    puts("Engine asset host tests: OK");
    return 0;
}

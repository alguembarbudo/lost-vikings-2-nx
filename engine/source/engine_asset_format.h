#ifndef LV2_ENGINE_ASSET_FORMAT_H
#define LV2_ENGINE_ASSET_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LV2_ENGINE_ASSET_OK = 0,
    LV2_ENGINE_ASSET_INVALID_HEADER,
    LV2_ENGINE_ASSET_INVALID_DIMENSIONS,
    LV2_ENGINE_ASSET_INVALID_RESERVED,
    LV2_ENGINE_ASSET_SIZE_OVERFLOW,
    LV2_ENGINE_ASSET_TRUNCATED_PAYLOAD,
    LV2_ENGINE_ASSET_TRAILING_DATA,
    LV2_ENGINE_ASSET_TRUNCATED_TEXT_HEADER,
    LV2_ENGINE_ASSET_TRUNCATED_TEXT
} Lv2EngineAssetResult;

/* Validate the complete binary payload before any runtime allocation/read. */
Lv2EngineAssetResult lv2_engine_validate_lsp2(const uint8_t *data, size_t size);
Lv2EngineAssetResult lv2_engine_validate_lft2(const uint8_t *data, size_t size);
Lv2EngineAssetResult lv2_engine_validate_txt2(const uint8_t *data, size_t size);
const char *lv2_engine_asset_result_string(Lv2EngineAssetResult result);

#ifdef __cplusplus
}
#endif

#endif

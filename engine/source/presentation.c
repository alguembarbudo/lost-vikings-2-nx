#include "presentation.h"

#include <stddef.h>

#define LV_PRESENTATION_CONFIG_VERSION 1u

void lv_presentation_config_defaults(LvPresentationConfig *config)
{
    if (!config)
        return;

    config->version = LV_PRESENTATION_CONFIG_VERSION;
    config->profile = LV_PRESENTATION_SNES_ORIGINAL;
    config->aspect = LV_ASPECT_ORIGINAL;
    config->scale = LV_SCALE_INTEGER;
    config->filter = LV_FILTER_NEAREST;
    config->dos_visuals_enabled = false;
}

void lv_presentation_config_sanitize(LvPresentationConfig *config)
{
    if (!config)
        return;

    if (config->version != LV_PRESENTATION_CONFIG_VERSION ||
        config->profile < LV_PRESENTATION_SNES_ORIGINAL ||
        config->profile > LV_PRESENTATION_HYBRID_3D ||
        config->aspect < LV_ASPECT_ORIGINAL ||
        config->aspect > LV_ASPECT_WIDESCREEN ||
        config->scale < LV_SCALE_INTEGER ||
        config->scale > LV_SCALE_FIT ||
        config->filter < LV_FILTER_NEAREST ||
        config->filter > LV_FILTER_LINEAR) {
        lv_presentation_config_defaults(config);
    }

    if (config->profile != LV_PRESENTATION_HYBRID_3D)
        config->dos_visuals_enabled = false;
}

bool lv_presentation_allows_dos_visuals(const LvPresentationConfig *config)
{
    return config &&
           config->profile == LV_PRESENTATION_HYBRID_3D &&
           config->dos_visuals_enabled;
}

LvOpeningMode lv_presentation_opening_mode(const LvPresentationConfig *config)
{
    return lv_presentation_allows_dos_visuals(config)
               ? LV_OPENING_DOS_FMV
               : LV_OPENING_SNES;
}

bool lv_presentation_toggle_dos_visuals(LvPresentationConfig *config)
{
    if (!config || config->profile != LV_PRESENTATION_HYBRID_3D)
        return false;

    config->dos_visuals_enabled = !config->dos_visuals_enabled;
    return true;
}

LvFilterMode lv_presentation_effective_filter(
    const LvPresentationConfig *config)
{
    if (!config || config->profile == LV_PRESENTATION_SNES_ORIGINAL)
        return LV_FILTER_NEAREST;

    return config->filter == LV_FILTER_LINEAR
               ? LV_FILTER_LINEAR
               : LV_FILTER_NEAREST;
}

static bool aspect_fit(int source_width, int source_height,
                       int output_width, int output_height,
                       LvViewport *viewport)
{
    if ((long long)output_width * source_height <=
        (long long)output_height * source_width) {
        viewport->width = output_width;
        viewport->height = (int)((long long)output_width * source_height /
                                 source_width);
    } else {
        viewport->height = output_height;
        viewport->width = (int)((long long)output_height * source_width /
                                source_height);
    }

    if (viewport->width < 1 || viewport->height < 1)
        return false;

    viewport->x = (output_width - viewport->width) / 2;
    viewport->y = (output_height - viewport->height) / 2;
    return true;
}

bool lv_presentation_viewport(int source_width, int source_height,
                              int output_width, int output_height,
                              LvScaleMode scale_mode, LvViewport *viewport)
{
    int scale;

    if (!viewport || source_width <= 0 || source_height <= 0 ||
        output_width <= 0 || output_height <= 0)
        return false;

    if (scale_mode == LV_SCALE_INTEGER) {
        int scale_x = output_width / source_width;
        int scale_y = output_height / source_height;
        scale = scale_x < scale_y ? scale_x : scale_y;

        if (scale >= 1) {
            viewport->width = source_width * scale;
            viewport->height = source_height * scale;
            viewport->x = (output_width - viewport->width) / 2;
            viewport->y = (output_height - viewport->height) / 2;
            return true;
        }
    } else if (scale_mode != LV_SCALE_FIT) {
        return false;
    }

    return aspect_fit(source_width, source_height,
                      output_width, output_height, viewport);
}

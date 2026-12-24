#ifndef LV2_PRESENTATION_H
#define LV2_PRESENTATION_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LV_PRESENTATION_SNES_ORIGINAL = 0,
    LV_PRESENTATION_SNES_ENHANCED = 1,
    LV_PRESENTATION_HYBRID_3D = 2
} LvPresentationProfile;

typedef enum {
    LV_ASPECT_ORIGINAL = 0,
    LV_ASPECT_WIDESCREEN = 1
} LvAspectMode;

typedef enum {
    LV_SCALE_INTEGER = 0,
    LV_SCALE_FIT = 1
} LvScaleMode;

typedef enum {
    LV_FILTER_NEAREST = 0,
    LV_FILTER_LINEAR = 1
} LvFilterMode;

typedef struct {
    unsigned int version;
    LvPresentationProfile profile;
    LvAspectMode aspect;
    LvScaleMode scale;
    LvFilterMode filter;
    bool dos_visuals_enabled;
} LvPresentationConfig;

typedef struct {
    int x;
    int y;
    int width;
    int height;
} LvViewport;

/* Safe defaults: faithful SNES presentation, no DOS extras or smoothing. */
void lv_presentation_config_defaults(LvPresentationConfig *config);

/* Replaces invalid enum/version values with safe defaults in-place. */
void lv_presentation_config_sanitize(LvPresentationConfig *config);

/* DOS-derived visual assets are only eligible in Hybrid and when enabled. */
bool lv_presentation_allows_dos_visuals(const LvPresentationConfig *config);

/* SNES Original always forces nearest-neighbor sampling. */
LvFilterMode lv_presentation_effective_filter(
    const LvPresentationConfig *config);

/*
 * Computes a centered, aspect-preserving viewport.
 * Integer scaling is used when a whole-number scale fits; if the output is
 * smaller than the source, it safely falls back to aspect-fit rather than
 * cropping or distorting the image.
 */
bool lv_presentation_viewport(int source_width, int source_height,
                              int output_width, int output_height,
                              LvScaleMode scale_mode, LvViewport *viewport);

/* Computes the world-space camera span for Original (8:7) or Widescreen. */
bool lv_presentation_camera_view(int output_width, int output_height,
                                 int zoom, LvAspectMode aspect_mode,
                                 int *view_width, int *view_height);

/* Clamp the camera while retaining sprite margins at level edges. */
int lv_presentation_camera_clamp(int camera, int level_extent, int view_extent,
                                 int margin_before, int margin_after);

#ifdef __cplusplus
}
#endif

#endif

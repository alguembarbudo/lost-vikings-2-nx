#include "presentation.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_defaults_and_sanitize(void)
{
    LvPresentationConfig config;

    memset(&config, 0xA5, sizeof(config));
    lv_presentation_config_defaults(&config);
    assert(config.version == 1u);
    assert(config.profile == LV_PRESENTATION_SNES_ORIGINAL);
    assert(config.aspect == LV_ASPECT_ORIGINAL);
    assert(config.scale == LV_SCALE_INTEGER);
    assert(config.filter == LV_FILTER_NEAREST);
    assert(!config.dos_visuals_enabled);

    config.profile = (LvPresentationProfile)99;
    lv_presentation_config_sanitize(&config);
    assert(config.profile == LV_PRESENTATION_SNES_ORIGINAL);
    assert(config.aspect == LV_ASPECT_ORIGINAL);
    assert(!config.dos_visuals_enabled);

    config.profile = LV_PRESENTATION_SNES_ENHANCED;
    config.dos_visuals_enabled = true;
    lv_presentation_config_sanitize(&config);
    assert(!config.dos_visuals_enabled);
}

static void test_profile_gates(void)
{
    LvPresentationConfig config;

    lv_presentation_config_defaults(&config);
    config.filter = LV_FILTER_LINEAR;
    assert(lv_presentation_effective_filter(&config) == LV_FILTER_NEAREST);
    assert(!lv_presentation_allows_dos_visuals(&config));

    config.profile = LV_PRESENTATION_HYBRID_3D;
    config.dos_visuals_enabled = true;
    assert(lv_presentation_allows_dos_visuals(&config));
    assert(lv_presentation_effective_filter(&config) == LV_FILTER_LINEAR);

    config.dos_visuals_enabled = false;
    assert(!lv_presentation_allows_dos_visuals(&config));
}

static void test_integer_viewport(void)
{
    LvViewport viewport;

    assert(lv_presentation_viewport(256, 224, 1280, 720,
                                    LV_SCALE_INTEGER, &viewport));
    assert(viewport.width == 768);
    assert(viewport.height == 672);
    assert(viewport.x == 256);
    assert(viewport.y == 24);

    assert(lv_presentation_viewport(256, 224, 1920, 1080,
                                    LV_SCALE_INTEGER, &viewport));
    assert(viewport.width == 1024);
    assert(viewport.height == 896);
    assert(viewport.x == 448);
    assert(viewport.y == 92);
}

static void test_aspect_fit_and_small_output(void)
{
    LvViewport viewport;

    assert(lv_presentation_viewport(256, 224, 1280, 720,
                                    LV_SCALE_FIT, &viewport));
    assert(viewport.width == 822);
    assert(viewport.height == 720);
    assert(viewport.x == 229);
    assert(viewport.y == 0);

    /* Integer mode falls back to aspect-fit rather than cropping. */
    assert(lv_presentation_viewport(640, 480, 320, 240,
                                    LV_SCALE_INTEGER, &viewport));
    assert(viewport.width == 320);
    assert(viewport.height == 240);
    assert(viewport.x == 0);
    assert(viewport.y == 0);

    assert(lv_presentation_viewport(320, 240, 240, 320,
                                    LV_SCALE_FIT, &viewport));
    assert(viewport.width == 240);
    assert(viewport.height == 180);
    assert(viewport.x == 0);
    assert(viewport.y == 70);
}

static void test_camera_view_modes(void)
{
    int width = 0, height = 0;

    assert(lv_presentation_camera_view(1280, 720, 2, LV_ASPECT_ORIGINAL,
                                       &width, &height));
    assert(width == 411 && height == 360);

    assert(lv_presentation_camera_view(1280, 720, 2, LV_ASPECT_WIDESCREEN,
                                       &width, &height));
    assert(width == 640 && height == 360);

    assert(lv_presentation_camera_view(1280, 720, 3, LV_ASPECT_ORIGINAL,
                                       &width, &height));
    assert(width == 274 && height == 240);

    assert(lv_presentation_camera_view(1280, 720, 3, LV_ASPECT_WIDESCREEN,
                                       &width, &height));
    assert(width == 426 && height == 240);

    assert(!lv_presentation_camera_view(1280, 720, 0, LV_ASPECT_ORIGINAL,
                                        &width, &height));
    assert(!lv_presentation_camera_view(1280, 720, 2, (LvAspectMode)99,
                                        &width, &height));
    assert(!lv_presentation_camera_view(1280, 720, 2, LV_ASPECT_ORIGINAL,
                                        NULL, &height));
}

static void test_camera_clamp_preserves_edge_margins(void)
{
    assert(lv_presentation_camera_clamp(-100, 512, 426, 10, 10) == -10);
    assert(lv_presentation_camera_clamp(1000, 512, 426, 10, 10) == 96);
    assert(lv_presentation_camera_clamp(50, 512, 426, 10, 10) == 50);

    /* A view equal to the level still needs room for sprite overhang. */
    assert(lv_presentation_camera_clamp(-5, 512, 512, 10, 10) == -5);
    assert(lv_presentation_camera_clamp(100, 512, 512, 10, 10) == 10);

    /* A smaller level is centered inside the requested 16:9 camera span. */
    assert(lv_presentation_camera_clamp(0, 512, 640, 10, 10) == -64);

    /* Vertical margins are asymmetric: preserve the top, not the bottom. */
    assert(lv_presentation_camera_clamp(-100, 224, 200, 12, 0) == -12);
    assert(lv_presentation_camera_clamp(1000, 224, 200, 12, 0) == 24);
    assert(lv_presentation_camera_clamp(0, 224, 248, 12, 0) == -12);

    assert(lv_presentation_camera_clamp(0, 0, 200, 10, 10) == 0);
    assert(lv_presentation_camera_clamp(0, 200, 0, 10, 10) == 0);
}

static void test_invalid_dimensions(void)
{
    LvViewport viewport;

    assert(!lv_presentation_viewport(0, 224, 1280, 720,
                                    LV_SCALE_FIT, &viewport));
    assert(!lv_presentation_viewport(256, 224, 0, 720,
                                    LV_SCALE_FIT, &viewport));
    assert(!lv_presentation_viewport(256, 224, 1280, 720,
                                    (LvScaleMode)99, &viewport));
    assert(!lv_presentation_viewport(256, 224, 1280, 720,
                                    LV_SCALE_FIT, NULL));
}

int main(void)
{
    test_defaults_and_sanitize();
    test_profile_gates();
    test_integer_viewport();
    test_aspect_fit_and_small_output();
    test_camera_view_modes();
    test_camera_clamp_preserves_edge_margins();
    test_invalid_dimensions();
    puts("presentation host tests: OK");
    return 0;
}

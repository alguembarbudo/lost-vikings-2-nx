#ifndef LV2_OPENING_SCENE_H
#define LV2_OPENING_SCENE_H

#include <SDL.h>
#include <stdint.h>

typedef struct {
    SDL_Texture *sky;
    SDL_Texture *clouds_far;
    SDL_Texture *clouds_near;
    SDL_Texture *ocean;
    SDL_Texture *ship;
    SDL_Texture *flag_strip;
    SDL_Texture *foam;
    int flag_w;
    int flag_frame_h;
    int loaded;
} LvOpeningScene;

/*
 * Loads seven BMP layers from:
 *   <asset_root>/assets/opening_hybrid/
 *
 * Full-canvas layers are 1280x720. flag_strip.bmp is eight full-canvas
 * compact, cropped flag frames stacked vertically. Opaque sky uses RGB; other layers
 * use RGB with #FF00FE as the transparent color key. ship.bmp contains the
 * complete rigid ship with its flag cloth removed; the separate flag strip
 * is overlaid at the mast and follows the ship's vertical bob.
 *
 * Returns 1 only when every required layer is loaded.
 */
int lv_opening_scene_load(LvOpeningScene *scene,
                          SDL_Renderer *renderer,
                          const char *asset_root);

void lv_opening_scene_render(SDL_Renderer *renderer,
                             const LvOpeningScene *scene,
                             uint32_t elapsed_ms);

void lv_opening_scene_destroy(LvOpeningScene *scene);

#endif

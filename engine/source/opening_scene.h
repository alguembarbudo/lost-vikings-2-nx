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
    SDL_Texture *foam;
    int loaded;
} LvOpeningScene;

/*
 * Loads six full-canvas 1280x720 BMP layers from:
 *   <asset_root>/assets/opening_hybrid/
 *
 * Opaque sky uses RGB. Other layers use RGB with #FF00FE as the transparent
 * color key. The ship layer must contain the entire ship (hull, mast, rigging,
 * crow's nest and flag) against the key color.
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

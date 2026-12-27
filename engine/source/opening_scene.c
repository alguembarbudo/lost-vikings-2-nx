#include "opening_scene.h"

#include <stdio.h>
#include <string.h>

#include "opening_motion.h"

#define LV_OPENING_LAYER_DIR "/assets/opening_hybrid"
#define LV_OPENING_SCREEN_W 1280
#define LV_OPENING_SCREEN_H 720
#define LV_OPENING_FLAG_FRAMES 8
#define LV_OPENING_FLAG_X 635
#define LV_OPENING_FLAG_Y 30
#define LV_OPENING_TRANSPARENT_R 255
#define LV_OPENING_TRANSPARENT_G 0
#define LV_OPENING_TRANSPARENT_B 254

static int is_full_canvas(SDL_Texture *texture, const char *name)
{
    int width = 0, height = 0;

    if (!texture ||
        SDL_QueryTexture(texture, NULL, NULL, &width, &height) < 0 ||
        width != LV_OPENING_SCREEN_W || height != LV_OPENING_SCREEN_H) {
        SDL_Log("camada %s deve ser 1280x720; recebido %dx%d",
                name, width, height);
        return 0;
    }
    return 1;
}

static SDL_Texture *load_layer(SDL_Renderer *renderer,
                               const char *asset_root,
                               const char *filename,
                               int transparent)
{
    char path[768];
    SDL_Surface *surface;
    SDL_Texture *texture;

    if (SDL_snprintf(path, sizeof(path), "%s%s/%s",
                     asset_root, LV_OPENING_LAYER_DIR, filename) >= (int)sizeof(path)) {
        SDL_Log("caminho da camada da abertura excede o limite: %s", filename);
        return NULL;
    }

    surface = SDL_LoadBMP(path);
    if (!surface) {
        SDL_Log("camada da abertura indisponivel (%s): %s", path, SDL_GetError());
        return NULL;
    }

    if (transparent) {
        Uint32 key = SDL_MapRGB(surface->format,
                                LV_OPENING_TRANSPARENT_R,
                                LV_OPENING_TRANSPARENT_G,
                                LV_OPENING_TRANSPARENT_B);
        if (SDL_SetColorKey(surface, SDL_TRUE, key) < 0) {
            SDL_Log("nao foi possivel configurar transparencia em %s: %s",
                    path, SDL_GetError());
            SDL_FreeSurface(surface);
            return NULL;
        }
    }

    texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    if (!texture) {
        SDL_Log("nao foi possivel criar textura %s: %s", path, SDL_GetError());
        return NULL;
    }

    if (transparent)
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
    return texture;
}

void lv_opening_scene_destroy(LvOpeningScene *scene)
{
    if (!scene)
        return;

    if (scene->sky) SDL_DestroyTexture(scene->sky);
    if (scene->clouds_far) SDL_DestroyTexture(scene->clouds_far);
    if (scene->clouds_near) SDL_DestroyTexture(scene->clouds_near);
    if (scene->ocean) SDL_DestroyTexture(scene->ocean);
    if (scene->ship) SDL_DestroyTexture(scene->ship);
    if (scene->flag_strip) SDL_DestroyTexture(scene->flag_strip);
    if (scene->foam) SDL_DestroyTexture(scene->foam);
    SDL_memset(scene, 0, sizeof(*scene));
}

int lv_opening_scene_load(LvOpeningScene *scene,
                          SDL_Renderer *renderer,
                          const char *asset_root)
{
    if (!scene || !renderer || !asset_root || !asset_root[0])
        return 0;

    SDL_memset(scene, 0, sizeof(*scene));
    scene->sky = load_layer(renderer, asset_root, "sky.bmp", 0);
    scene->clouds_far = load_layer(renderer, asset_root, "clouds_far.bmp", 1);
    scene->clouds_near = load_layer(renderer, asset_root, "clouds_near.bmp", 1);
    scene->ocean = load_layer(renderer, asset_root, "ocean.bmp", 1);
    scene->ship = load_layer(renderer, asset_root, "ship.bmp", 1);
    scene->flag_strip = load_layer(renderer, asset_root, "flag_strip.bmp", 1);
    scene->foam = load_layer(renderer, asset_root, "foam.bmp", 1);

    if (!scene->sky || !scene->clouds_far || !scene->clouds_near ||
        !scene->ocean || !scene->ship || !scene->flag_strip || !scene->foam ||
        !is_full_canvas(scene->sky, "sky.bmp") ||
        !is_full_canvas(scene->clouds_far, "clouds_far.bmp") ||
        !is_full_canvas(scene->clouds_near, "clouds_near.bmp") ||
        !is_full_canvas(scene->ocean, "ocean.bmp") ||
        !is_full_canvas(scene->ship, "ship.bmp") ||
        !is_full_canvas(scene->foam, "foam.bmp")) {
        lv_opening_scene_destroy(scene);
        return 0;
    }

    {
        int flag_w = 0, flag_h = 0;
        if (SDL_QueryTexture(scene->flag_strip, NULL, NULL, &flag_w, &flag_h) < 0 ||
            flag_w <= 0 || flag_w > 512 || flag_h <= 0 ||
            flag_h % LV_OPENING_FLAG_FRAMES != 0 ||
            flag_h / LV_OPENING_FLAG_FRAMES > 256) {
            SDL_Log("flag_strip.bmp deve conter 8 quadros verticais compactos; recebido %dx%d",
                    flag_w, flag_h);
            lv_opening_scene_destroy(scene);
            return 0;
        }
        scene->flag_w = flag_w;
        scene->flag_frame_h = flag_h / LV_OPENING_FLAG_FRAMES;
    }

    scene->loaded = 1;
    return 1;
}

static void draw_parallax(SDL_Renderer *renderer,
                            SDL_Texture *texture,
                            int output_w,
                            int output_h,
                            int offset_x)
{
    SDL_Rect dst;

    if (!texture || output_w <= 0 || output_h <= 0)
        return;

    dst.x = offset_x;
    dst.y = 0;
    dst.w = output_w;
    dst.h = output_h;
    SDL_RenderCopy(renderer, texture, NULL, &dst);
}

static void draw_wrapped(SDL_Renderer *renderer,
                         SDL_Texture *texture,
                         int output_w,
                         int output_h,
                         int offset_x,
                         int y_offset)
{
    SDL_Rect dst;
    int x;

    if (!texture || output_w <= 0 || output_h <= 0)
        return;

    offset_x %= output_w;
    if (offset_x < 0)
        offset_x += output_w;

    dst.y = y_offset;
    dst.w = output_w;
    dst.h = output_h;
    for (x = offset_x - output_w; x <= output_w; x += output_w) {
        dst.x = x;
        SDL_RenderCopy(renderer, texture, NULL, &dst);
    }
}

void lv_opening_scene_render(SDL_Renderer *renderer,
                             const LvOpeningScene *scene,
                             uint32_t elapsed_ms)
{
    int output_w = LV_OPENING_SCREEN_W;
    int output_h = LV_OPENING_SCREEN_H;
    int bob;

    if (!renderer || !scene || !scene->loaded)
        return;

    if (SDL_GetRendererOutputSize(renderer, &output_w, &output_h) < 0) {
        output_w = LV_OPENING_SCREEN_W;
        output_h = LV_OPENING_SCREEN_H;
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    /* The distant layers drift more slowly than the moving water surface. */
    SDL_RenderCopy(renderer, scene->sky, NULL,
                   &(SDL_Rect){0, 0, output_w, output_h});
    draw_parallax(renderer, scene->clouds_far, output_w, output_h,
                  -(int)(elapsed_ms * 2u / 1000u));
    draw_parallax(renderer, scene->clouds_near, output_w, output_h,
                  -(int)(elapsed_ms * 5u / 1000u));

    /* Ocean and crest foam move independently of the vessel. */
    draw_wrapped(renderer, scene->ocean, output_w, output_h,
                 -(int)(elapsed_ms * 24u / 1000u), 0);

    bob = lv_opening_ship_bob_offset(elapsed_ms, 10, 2600);
    {
        SDL_Rect ship_dst = {0, bob, output_w, output_h};
        SDL_Rect flag_src;
        SDL_Rect flag_dst;
        int frame = (int)((elapsed_ms / 160u) % LV_OPENING_FLAG_FRAMES);

        SDL_RenderCopy(renderer, scene->ship, NULL, &ship_dst);
        flag_src.x = 0;
        flag_src.y = frame * scene->flag_frame_h;
        flag_src.w = scene->flag_w;
        flag_src.h = scene->flag_frame_h;
        flag_dst.x = (LV_OPENING_FLAG_X * output_w) / LV_OPENING_SCREEN_W;
        flag_dst.y = bob + (LV_OPENING_FLAG_Y * output_h) / LV_OPENING_SCREEN_H;
        flag_dst.w = (scene->flag_w * output_w) / LV_OPENING_SCREEN_W;
        flag_dst.h = (scene->flag_frame_h * output_h) / LV_OPENING_SCREEN_H;
        SDL_RenderCopy(renderer, scene->flag_strip, &flag_src, &flag_dst);
    }

    /* Foreground foam may overlap the lower hull; it is never attached to it. */
    draw_wrapped(renderer, scene->foam, output_w, output_h,
                 -(int)(elapsed_ms * 24u / 1000u), 0);
}

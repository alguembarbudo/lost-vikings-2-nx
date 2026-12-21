/*
 * The Lost Vikings 2 - Nintendo Switch port
 * Engine skeleton: SDL2 + libnx.
 *
 * Loads indexed levels exported by tools/snes_convert.py (LVL2 format)
 * from the SD card and shows them scaled to the window.
 * Left/right (D-pad, stick or arrow keys) switches level, (+) exits.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>
#include <SDL.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define MAX_LEVELS 256

/* tried in order until assets/levels.txt is found */
static const char *ASSET_ROOTS[] = {
    "sdmc:/switch/lost-vikings-2-nx",
    "romfs:/",
    NULL,
};

typedef struct {
    char file[160];
    char short_name[48];
    int width, height;
} LevelEntry;

static LevelEntry g_levels[MAX_LEVELS];
static int g_level_count;
static char g_root[256];

static int split_tabs(char *line, char **fields, int max)
{
    int n = 0;
    char *p = line;

    while (n < max) {
        char *tab;
        fields[n++] = p;
        tab = strchr(p, '\t');
        if (!tab)
            break;
        *tab = '\0';
        p = tab + 1;
    }
    return n;
}

static int read_manifest(void)
{
    int r;

    for (r = 0; ASSET_ROOTS[r]; r++) {
        char path[512];
        char *text, *line;
        size_t size = 0;

        snprintf(path, sizeof(path), "%s/assets/levels.txt", ASSET_ROOTS[r]);
        text = (char *)SDL_LoadFile(path, &size);
        if (!text)
            continue;
        snprintf(g_root, sizeof(g_root), "%s", ASSET_ROOTS[r]);
        line = text;
        while (line && *line) {
            char *eol = strchr(line, '\n');
            if (eol)
                *eol = '\0';
            if (line[0] && line[0] != '#' && g_level_count < MAX_LEVELS) {
                char *fields[6];
                if (split_tabs(line, fields, 6) == 6) {
                    LevelEntry *e = &g_levels[g_level_count++];
                    snprintf(e->short_name, sizeof(e->short_name), "%s", fields[1]);
                    snprintf(e->file, sizeof(e->file), "%s", fields[3]);
                    e->width = atoi(fields[4]);
                    e->height = atoi(fields[5]);
                }
            }
            line = eol ? eol + 1 : NULL;
        }
        SDL_free(text);
        return g_level_count;
    }
    return 0;
}

static SDL_Texture *load_level(SDL_Renderer *renderer, int idx, int *out_w, int *out_h)
{
    char path[512];
    size_t size = 0;
    Uint8 *data;
    Uint16 width, height, ncolors;
    Uint32 palette[256];
    Uint32 *pixels;
    SDL_Texture *texture;
    int i;

    snprintf(path, sizeof(path), "%s/assets/%s", g_root, g_levels[idx].file);
    data = (Uint8 *)SDL_LoadFile(path, &size);
    if (!data) {
        SDL_Log("SDL_LoadFile(%s): %s", path, SDL_GetError());
        return NULL;
    }
    if (size < 10 || memcmp(data, "LVL2", 4) != 0) {
        SDL_Log("arquivo LVL2 invalido: %s", path);
        SDL_free(data);
        return NULL;
    }
    width = (Uint16)(data[4] | (data[5] << 8));
    height = (Uint16)(data[6] | (data[7] << 8));
    ncolors = (Uint16)(data[8] | (data[9] << 8));
    if (ncolors > 256 || width == 0 || height == 0 ||
        size < (size_t)(10 + ncolors * 3 + width * height)) {
        SDL_Log("LVL2 truncado: %s (%u bytes)", path, (unsigned)size);
        SDL_free(data);
        return NULL;
    }
    for (i = 0; i < ncolors; i++) {
        Uint8 r = data[10 + i * 3 + 0];
        Uint8 g = data[10 + i * 3 + 1];
        Uint8 b = data[10 + i * 3 + 2];
        palette[i] = 0xFF000000u | ((Uint32)r << 16) | ((Uint32)g << 8) | b;
    }
    pixels = SDL_malloc((size_t)width * height * 4);
    if (!pixels) {
        SDL_free(data);
        return NULL;
    }
    for (i = 0; i < width * height; i++)
        pixels[i] = palette[data[10 + ncolors * 3 + i]];
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                SDL_TEXTUREACCESS_STATIC, width, height);
    if (texture)
        SDL_UpdateTexture(texture, NULL, pixels, width * 4);
    SDL_free(pixels);
    SDL_free(data);
    *out_w = width;
    *out_h = height;
    SDL_Log("nivel %d/%d: %s (%dx%d)", idx + 1, g_level_count,
            g_levels[idx].short_name, width, height);
    return texture;
}

int main(int argc, char *argv[])
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Event event;
    SDL_Texture *texture = NULL;
    int tex_w = 0, tex_h = 0;
    int current = 0;
    int done = 0;
    int axis_latched = 0;

    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    window = SDL_CreateWindow("Lost Vikings 2 NX", 0, 0, SCREEN_W, SCREEN_H, 0);
    if (!window) {
        SDL_Log("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, -1,
                                 SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    if (SDL_JoystickOpen(0) == NULL)
        SDL_Log("SDL_JoystickOpen: %s", SDL_GetError());

    if (!read_manifest())
        SDL_Log("assets/levels.txt nao encontrado (SD: sdmc:/switch/lost-vikings-2-nx)");
    else
        texture = load_level(renderer, current, &tex_w, &tex_h);

    while (!done) {
        int reload = 0;

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_QUIT:
                done = 1;
                break;
            case SDL_KEYDOWN:
                if (event.key.keysym.sym == SDLK_LEFT && current > 0) {
                    current--;
                    reload = 1;
                } else if (event.key.keysym.sym == SDLK_RIGHT && current + 1 < g_level_count) {
                    current++;
                    reload = 1;
                } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                    done = 1;
                }
                break;
            case SDL_JOYBUTTONDOWN:
                if (event.jbutton.which == 0) {
                    int b = event.jbutton.button;
                    if (b == 10) { /* (+) */
                        done = 1;
                    } else if ((b == 12 || b == 11) && current > 0) {
                        current--;
                        reload = 1;
                    } else if ((b == 14 || b == 13) && current + 1 < g_level_count) {
                        current++;
                        reload = 1;
                    }
                }
                break;
            case SDL_JOYAXISMOTION:
                if (event.jaxis.axis == 0) {
                    if (event.jaxis.value < -20000 && !axis_latched) {
                        axis_latched = 1;
                        if (current > 0) {
                            current--;
                            reload = 1;
                        }
                    } else if (event.jaxis.value > 20000 && !axis_latched) {
                        axis_latched = 1;
                        if (current + 1 < g_level_count) {
                            current++;
                            reload = 1;
                        }
                    } else if (abs(event.jaxis.value) < 8000) {
                        axis_latched = 0;
                    }
                }
                break;
            default:
                break;
            }
        }
        if (reload) {
            if (texture)
                SDL_DestroyTexture(texture);
            texture = load_level(renderer, current, &tex_w, &tex_h);
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        if (texture && tex_w > 0 && tex_h > 0) {
            int scale = SCREEN_W / tex_w;
            int scale_y = SCREEN_H / tex_h;
            SDL_Rect dst;
            if (scale_y < scale)
                scale = scale_y;
            if (scale < 1)
                scale = 1;
            dst.x = (SCREEN_W - tex_w * scale) / 2;
            dst.y = (SCREEN_H - tex_h * scale) / 2;
            dst.w = tex_w * scale;
            dst.h = tex_h * scale;
            SDL_RenderCopy(renderer, texture, NULL, &dst);
        } else {
            SDL_Rect full = {0, 0, SCREEN_W, SCREEN_H};
            SDL_SetRenderDrawColor(renderer, 120, 20, 20, 255);
            SDL_RenderFillRect(renderer, &full);
        }
        if (g_level_count > 0) {
            SDL_Rect bar = {0, SCREEN_H - 6, SCREEN_W, 6};
            SDL_Rect fill = {0, SCREEN_H - 6, SCREEN_W * (current + 1) / g_level_count, 6};
            SDL_SetRenderDrawColor(renderer, 50, 50, 50, 255);
            SDL_RenderFillRect(renderer, &bar);
            SDL_SetRenderDrawColor(renderer, 90, 200, 120, 255);
            SDL_RenderFillRect(renderer, &fill);
        }
        SDL_RenderPresent(renderer);
    }

    if (texture)
        SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

/*
 * The Lost Vikings 2 - Nintendo Switch port
 * Engine skeleton: SDL2 + libnx.
 *
 * Loads SNES levels exported by tools/snes_convert.py (LVM2: indexed tiles
 * + foreground/background tilemaps) from the SD card, composites them once
 * into a texture and shows them with a pannable camera.
 *
 * Controls: stick / D-pad / arrow keys pan, Q/E or L/R switches level,
 * TAB cycles the zoom, (+) exits.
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

typedef struct {
    int width, height;
} LevelInfo;

static LevelEntry g_levels[MAX_LEVELS];
static int g_level_count;
static char g_root[256];

static Uint16 rd16(const Uint8 *p)
{
    return (Uint16)(p[0] | (p[1] << 8));
}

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

/* Composites an LVM2 level (same logic as render_lvm2() in snes_convert.py). */
static SDL_Texture *build_level_texture(SDL_Renderer *renderer, const Uint8 *data,
                                       size_t size, LevelInfo *info)
{
    Uint16 width, height, tile_px, map_w, map_h, tile_count, ncolors, bg_w, bg_h;
    Uint8 bpp;
    const Uint8 *pal, *fg, *bg, *tiles;
    size_t need;
    Uint32 palette[256];
    Uint32 *img;
    SDL_Texture *texture;
    int x, y, yy, xx, ts;

    if (size < 24 || memcmp(data, "LVM2", 4) != 0) {
        SDL_Log("arquivo LVM2 invalido");
        return NULL;
    }
    width = rd16(data + 4);
    height = rd16(data + 6);
    tile_px = rd16(data + 8);
    map_w = rd16(data + 10);
    map_h = rd16(data + 12);
    tile_count = rd16(data + 14);
    ncolors = rd16(data + 16);
    bg_w = rd16(data + 18);
    bg_h = rd16(data + 20);
    bpp = data[22];
    if (ncolors > 256 || tile_px == 0 || map_w == 0 || map_h == 0 ||
        width != map_w * tile_px || height != map_h * tile_px) {
        SDL_Log("LVM2 com cabecalho incoerente");
        return NULL;
    }
    need = 24 + (size_t)ncolors * 3 + (size_t)map_w * map_h * 2 +
           (size_t)bg_w * bg_h * 2 + (size_t)tile_count * tile_px * tile_px;
    if (size < need) {
        SDL_Log("LVM2 truncado (%u < %u)", (unsigned)size, (unsigned)need);
        return NULL;
    }
    pal = data + 24;
    fg = pal + ncolors * 3;
    bg = fg + map_w * map_h * 2;
    tiles = bg + bg_w * bg_h * 2;
    for (x = 0; x < ncolors; x++)
        palette[x] = 0xFF000000u | ((Uint32)pal[x * 3] << 16) |
                     ((Uint32)pal[x * 3 + 1] << 8) | pal[x * 3 + 2];

    img = SDL_malloc((size_t)width * height * 4);
    if (!img)
        return NULL;
    SDL_memset(img, 0, (size_t)width * height * 4);
    ts = tile_px * tile_px;

    if (bg_w && bg_h) {
        for (y = 0; y < map_h; y++) {
            for (x = 0; x < map_w; x++) {
                Uint16 ti = rd16(bg + ((y % bg_h) * bg_w + (x % bg_w)) * 2) & 0x3FF;
                const Uint8 *t;
                if (ti >= tile_count)
                    continue;
                t = tiles + (size_t)ti * ts;
                for (yy = 0; yy < tile_px; yy++) {
                    int dst = (y * tile_px + yy) * width + x * tile_px;
                    for (xx = 0; xx < tile_px; xx++) {
                        Uint8 c = t[yy * tile_px + xx];
                        if (c)
                            img[dst + xx] = palette[c];
                    }
                }
            }
        }
    }
    for (y = 0; y < map_h; y++) {
        for (x = 0; x < map_w; x++) {
            Uint16 v = rd16(fg + (y * map_w + x) * 2);
            Uint16 ti = v & 0x3FF;
            int flip_h = (bpp == 8) ? ((v >> 14) & 1) : 0;
            int flip_v = (bpp == 8) ? ((v >> 15) & 1) : 0;
            const Uint8 *t;
            if (ti >= tile_count)
                continue;
            t = tiles + (size_t)ti * ts;
            for (yy = 0; yy < tile_px; yy++) {
                int sy = flip_v ? tile_px - 1 - yy : yy;
                int dst = (y * tile_px + yy) * width + x * tile_px;
                for (xx = 0; xx < tile_px; xx++) {
                    int sx = flip_h ? tile_px - 1 - xx : xx;
                    Uint8 c = t[sy * tile_px + sx];
                    if (c)
                        img[dst + xx] = palette[c];
                }
            }
        }
    }

    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                SDL_TEXTUREACCESS_STATIC, width, height);
    if (texture)
        SDL_UpdateTexture(texture, NULL, img, width * 4);
    SDL_free(img);
    info->width = width;
    info->height = height;
    return texture;
}

static SDL_Texture *load_level(SDL_Renderer *renderer, int idx, LevelInfo *info)
{
    char path[512];
    size_t size = 0;
    Uint8 *data;
    SDL_Texture *texture;

    snprintf(path, sizeof(path), "%s/assets/%s", g_root, g_levels[idx].file);
    data = (Uint8 *)SDL_LoadFile(path, &size);
    if (!data) {
        SDL_Log("SDL_LoadFile(%s): %s", path, SDL_GetError());
        return NULL;
    }
    texture = build_level_texture(renderer, data, size, info);
    SDL_free(data);
    if (texture)
        SDL_Log("nivel %d/%d: %s (%dx%d)", idx + 1, g_level_count,
                g_levels[idx].short_name, info->width, info->height);
    return texture;
}

int main(int argc, char *argv[])
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Joystick *joy;
    SDL_Event event;
    SDL_Texture *texture = NULL;
    LevelInfo info = {0, 0};
    int current = 0;
    int zoom = 2;
    int cam_x = 0, cam_y = 0;
    int done = 0;

    (void)argc;
    (void)argv;

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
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
    joy = SDL_JoystickOpen(0);
    if (!joy)
        SDL_Log("SDL_JoystickOpen: %s", SDL_GetError());

    if (!read_manifest())
        SDL_Log("assets/levels.txt nao encontrado (SD: sdmc:/switch/lost-vikings-2-nx)");
    else
        texture = load_level(renderer, current, &info);

    while (!done) {
        int reload = 0;

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_QUIT:
                done = 1;
                break;
            case SDL_KEYDOWN:
                switch (event.key.keysym.sym) {
                case SDLK_q: case SDLK_PAGEUP:
                    if (current > 0) { current--; reload = 1; }
                    break;
                case SDLK_e: case SDLK_PAGEDOWN:
                    if (current + 1 < g_level_count) { current++; reload = 1; }
                    break;
                case SDLK_TAB:
                    zoom = zoom % 3 + 1;
                    break;
                case SDLK_ESCAPE:
                    done = 1;
                    break;
                default:
                    break;
                }
                break;
            case SDL_JOYBUTTONDOWN:
                if (event.jbutton.which == 0) {
                    int b = event.jbutton.button;
                    if (b == 10) { /* (+) */
                        done = 1;
                    } else if ((b == 6 || b == 8) && current > 0) {
                        current--;
                        reload = 1;
                    } else if ((b == 7 || b == 9) && current + 1 < g_level_count) {
                        current++;
                        reload = 1;
                    } else if (b == 2 || b == 3) {
                        zoom = zoom % 3 + 1;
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
            texture = load_level(renderer, current, &info);
            cam_x = cam_y = 0;
        }

        if (texture && info.width > 0 && info.height > 0) {
            const Uint8 *keys = SDL_GetKeyboardState(NULL);
            int ax = joy ? SDL_JoystickGetAxis(joy, 0) : 0;
            int ay = joy ? SDL_JoystickGetAxis(joy, 1) : 0;
            int dx = 0, dy = 0;
            SDL_Rect src, dst;
            int view_w, view_h;

            if (ax < -12000 || ax > 12000)
                dx = ax * 10 / 32768;
            if (ay < -12000 || ay > 12000)
                dy = ay * 10 / 32768;
            if (keys[SDL_SCANCODE_LEFT]) dx = -6;
            if (keys[SDL_SCANCODE_RIGHT]) dx = 6;
            if (keys[SDL_SCANCODE_UP]) dy = -6;
            if (keys[SDL_SCANCODE_DOWN]) dy = 6;
            if (joy) {
                if (SDL_JoystickGetButton(joy, 12)) dx = -6;
                if (SDL_JoystickGetButton(joy, 14)) dx = 6;
                if (SDL_JoystickGetButton(joy, 13)) dy = -6;
                if (SDL_JoystickGetButton(joy, 15)) dy = 6;
            }
            cam_x += dx;
            cam_y += dy;

            view_w = SCREEN_W / zoom;
            view_h = SCREEN_H / zoom;
            if (view_w > info.width)
                view_w = info.width;
            if (view_h > info.height)
                view_h = info.height;
            if (cam_x > info.width - view_w) cam_x = info.width - view_w;
            if (cam_y > info.height - view_h) cam_y = info.height - view_h;
            if (cam_x < 0) cam_x = 0;
            if (cam_y < 0) cam_y = 0;

            src.x = cam_x;
            src.y = cam_y;
            src.w = view_w;
            src.h = view_h;
            dst.x = (SCREEN_W - view_w * zoom) / 2;
            dst.y = (SCREEN_H - view_h * zoom) / 2;
            dst.w = view_w * zoom;
            dst.h = view_h * zoom;

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, &src, &dst);
        } else {
            SDL_Rect full = {0, 0, SCREEN_W, SCREEN_H};
            SDL_SetRenderDrawColor(renderer, 120, 20, 20, 255);
            SDL_RenderClear(renderer);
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
    if (joy)
        SDL_JoystickClose(joy);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

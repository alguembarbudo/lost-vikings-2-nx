/*
 * The Lost Vikings 2 - Nintendo Switch port
 * Engine skeleton: SDL2 + libnx.
 *
 * Loads SNES levels exported by tools/snes_convert.py (LVM2: indexed tiles
 * + foreground/background tilemaps) from the SD card, composites them once
 * into a texture and shows them with a pannable camera. Loops the DOS music
 * tracks (WAV), mixes SFX and can play the DOS FMV intro (VBV1).
 *
 * Controls: stick / D-pad move, A operates and reads messages, B acts
 * (Erik jumps, Baelog swings the sword, Olaf raises the shield), X uses the
 * selected item, Y uses the special ability (Erik turbo, Baelog bionic arm,
 * Olaf gas boost), L/R switch viking, minus opens the inventory, plus or R3
 * opens the pause overlay, ZL/ZR switch level (dev), TAB cycles zoom. On the title screen A/Start advances; V/S are development shortcuts
 * for the DOS/SNES introductions.
 */

#include <ctype.h>
#include <limits.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>
#include <SDL.h>

#include "vb.h"
#include "physics.h"
#include "abilities.h"
#include "lvm2_format.h"
#include "presentation.h"
#include "opening_scene.h"

#define SCREEN_W 1280
#define SCREEN_H 720
#define MAX_LEVELS 256

/* tried in order until assets/levels.txt is found */
#define ASSET_ROOT "sdmc:/switch/lost-vikings-2-nx"
static const char *ASSET_ROOTS[] = {
    ASSET_ROOT,
    "romfs:/",
    NULL,
};

typedef struct {
    char file[160];
    char short_name[48];
    int width, height;
    int id;
    int next;
} LevelEntry;

typedef struct {
    int x, y, w, h; /* x/y are the object's center */
    int kind, param1, param2;
} LevelObject;

typedef struct {
    int width, height;
    int tile_px, map_w, map_h;
    Uint16 *attrs; /* atributo de colisão (v >> 10) por tile */
    LevelObject *objects;
    int object_count;
} LevelInfo;

/* Entidade de runtime: separa os dados do nivel do estado vivo. */
typedef struct {
    LevelObject def; /* x, y (centro), center_x, center_y, kind, param1, param2 */
    int active;
    int text_pos;    /* posicao do texto resolvido, -1 se nao conversavel */
} Entity;

static Entity *g_entities;
static int g_entity_count;
static int g_key_count;

static LevelEntry g_levels[MAX_LEVELS];
static int g_level_count;
static char g_root[256];
static FILE *g_log;

/* além do log padrão, grava as mensagens em sdmc:/switch/lost-vikings-2-nx/engine.log */
static void log_to_file(void *userdata, int category, SDL_LogPriority priority,
                        const char *message)
{
    (void)userdata;
    (void)category;
    (void)priority;
    if (g_log) {
        fprintf(g_log, "%s\n", message);
        fflush(g_log);
    }
}

static void open_log(void)
{
    g_log = fopen(ASSET_ROOT "/engine.log", "w");
    if (g_log)
        SDL_LogSetOutputFunction(log_to_file, NULL);
}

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

/* Resolve a level by stable manifest name; callers define sequence order. */
static int find_level_index_by_name(const LevelEntry *levels, int count, const char *name)
{
    int i;
    for (i = 0; i < count; i++) {
        if (strcmp(levels[i].short_name, name) == 0)
            return i;
    }
    return -1;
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
        while (line) {
            char *eol = strchr(line, '\n');
            if (eol)
                *eol = '\0';
            if (*line && line[strlen(line) - 1] == '\r')
                line[strlen(line) - 1] = '\0';
            if (line[0] && line[0] != '#' && g_level_count < MAX_LEVELS) {
                char *fields[7];
                int n = split_tabs(line, fields, 7);
                if (n >= 6) {
                    LevelEntry *e = &g_levels[g_level_count++];
                    snprintf(e->short_name, sizeof(e->short_name), "%s", fields[1]);
                    snprintf(e->file, sizeof(e->file), "%s", fields[3]);
                    e->width = atoi(fields[4]);
                    e->height = atoi(fields[5]);
                    e->id = atoi(fields[0]);
                    e->next = (n >= 7) ? atoi(fields[6]) : -1;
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
    Lv2Lvm2View lvm2_view;
    Lv2Lvm2Result lvm2_result;
    Uint32 palette[256];
    Uint32 *img;
    Uint16 *attrs;
    LevelObject *objects = NULL;
    SDL_Texture *texture;
    int x, y, yy, xx, ts, count, i;

    lvm2_result = lv2_lvm2_parse((const uint8_t *)data, size, &lvm2_view);
    if (lvm2_result != LV2_LVM2_OK) {
        SDL_Log("arquivo LVM2 invalido: %s",
                lv2_lvm2_result_string(lvm2_result));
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
    /* Use only offsets already checked by the LVM2 parser. */
    pal = data + lvm2_view.palette_offset;
    fg = data + lvm2_view.foreground_offset;
    bg = data + lvm2_view.background_offset;
    tiles = data + lvm2_view.tiles_offset;
    for (x = 0; x < ncolors; x++)
        palette[x] = 0xFF000000u | ((Uint32)pal[x * 3] << 16) |
                     ((Uint32)pal[x * 3 + 1] << 8) | pal[x * 3 + 2];

    img = SDL_malloc((size_t)width * height * 4);
    if (!img) {
        SDL_Log("sem memoria para a imagem do nivel");
        return NULL;
    }
    SDL_memset(img, 0, (size_t)width * height * 4);
    ts = tile_px * tile_px;

    if (bg_w && bg_h) {
        for (y = 0; y < map_h; y++) {
            for (x = 0; x < map_w; x++) {
                size_t bg_index = (size_t)(y % bg_h) * bg_w + (size_t)(x % bg_w);
                Uint16 ti = rd16(bg + bg_index * 2u) & 0x3FF;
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
            Uint16 v = rd16(fg + ((size_t)y * map_w + (size_t)x) * 2u);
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
    if (!texture) {
        SDL_Log("SDL_CreateTexture do nivel: %s", SDL_GetError());
        SDL_free(img);
        return NULL;
    }
    if (SDL_UpdateTexture(texture, NULL, img, width * 4) < 0) {
        SDL_Log("SDL_UpdateTexture do nivel: %s", SDL_GetError());
        SDL_DestroyTexture(texture);
        SDL_free(img);
        return NULL;
    }
    SDL_free(img);
    attrs = SDL_malloc((size_t)map_w * map_h * sizeof(Uint16));
    if (!attrs) {
        SDL_DestroyTexture(texture);
        SDL_Log("sem memoria para os atributos do nivel");
        return NULL;
    }
    for (x = 0; x < map_w * map_h; x++)
        attrs[x] = (Uint16)(rd16(fg + (size_t)x * 2u) >> 10);
    /* A tabela é obrigatória e foi validada antes de qualquer leitura. */
    count = (int)lvm2_view.object_count;
    if (count > 0) {
        objects = SDL_malloc((size_t)count * sizeof(LevelObject));
        if (!objects) {
            SDL_free(attrs);
            SDL_DestroyTexture(texture);
            SDL_Log("sem memoria para os objetos do nivel");
            return NULL;
        }
        for (i = 0; i < count; i++) {
            const Uint8 *o = data + lvm2_view.object_data_offset + (size_t)i * 14;
            LevelObject *obj = &objects[i];
            obj->x = (Sint16)rd16(o);
            obj->y = (Sint16)rd16(o + 2);
            obj->w = rd16(o + 4);
            obj->h = rd16(o + 6);
            obj->kind = rd16(o + 8);
            obj->param1 = rd16(o + 10);
            obj->param2 = rd16(o + 12);
        }
    }
    /* So publica depois que todas as alocacoes deram certo. */
    info->width = width;
    info->height = height;
    info->tile_px = tile_px;
    info->map_w = map_w;
    info->map_h = map_h;
    info->attrs = attrs;
    info->objects = objects;
    info->object_count = count;
    return texture;
}

/* próximo nível na ordem do jogo (campo next_level do def), com fallback */
static int next_level_index(int current)
{
    int nxt = g_levels[current].next;
    int i;

    if (nxt >= 0 && nxt != 0xFFFF) {
        for (i = 0; i < g_level_count; i++)
            if (g_levels[i].id == nxt)
                return i;
    }
    return (current + 1) % g_level_count;
}

static SDL_Texture *load_level(SDL_Renderer *renderer, int idx, LevelInfo *info){
    char path[512];
    size_t size = 0;
    Uint8 *data;
    SDL_Texture *texture;

    /* O chamador ja liberou attrs/objects. Se a carga falhar, info fica vazio
     * (object_count 0), nunca com dados do nivel anterior ou lixo da pilha. */
    memset(info, 0, sizeof(*info));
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

/* ------------------------------------------------------------------ audio */

typedef struct {
    Uint8 *pcm;
    Uint32 len;
    int rate;
} Track;

typedef struct {
    Sint16 *buf;
    size_t len, pos;
    int active;
} Voice;

#define MAX_VOICES 8

static char g_track_names[64][256];
static int g_track_count;
static Track g_music;
static size_t g_music_pos;
static int g_music_index = -1;
static int g_music_paused;
static SDL_AudioDeviceID g_audio;
static int g_audio_rate;
static Voice g_voices[MAX_VOICES];
static Track g_movie;
static size_t g_movie_pos;
static volatile int g_movie_active;

static char g_sfx_names[1024][512];
static int g_sfx_count;
static int g_sfx_index = -1;
static char g_sfx_label[128];

static int cmp_str(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

static int has_ext(const char *name, const char *ext)
{
    size_t len = strlen(name);
    size_t elen = strlen(ext);
    size_t i;

    if (len <= elen || name[len - elen - 1] != '.')
        return 0;
    for (i = 0; i < elen; i++)
        if (tolower((unsigned char)name[len - elen + i]) !=
            tolower((unsigned char)ext[i]))
            return 0;
    return 1;
}

static int list_music(void)
{
    char dir[512];
    DIR *d;
    struct dirent *ent;

    snprintf(dir, sizeof(dir), "%s/assets/music", g_root);
    d = opendir(dir);
    if (!d) {
        SDL_Log("sem %s", dir);
        return 0;
    }
    while ((ent = readdir(d)) && g_track_count < 64) {
        if (has_ext(ent->d_name, "wav"))
            snprintf(g_track_names[g_track_count++], sizeof(g_track_names[0]),
                     "%s", ent->d_name);
    }
    closedir(d);
    qsort(g_track_names, g_track_count, sizeof(g_track_names[0]), cmp_str);
    return g_track_count;
}

/* lists assets/sfx/<banco>/<arquivo>.wav as "<banco>/<arquivo>" */
static int list_sfx(void)
{
    char root[512];
    DIR *d;
    struct dirent *bank;

    snprintf(root, sizeof(root), "%s/assets/sfx", g_root);
    d = opendir(root);
    if (!d)
        return 0;
    while ((bank = readdir(d)) && g_sfx_count < 1024) {
        char dir[768];
        DIR *bd;
        struct dirent *ent;

        if (bank->d_name[0] == '.')
            continue;
        snprintf(dir, sizeof(dir), "%s/%s", root, bank->d_name);
        bd = opendir(dir);
        if (!bd)
            continue;
        while ((ent = readdir(bd)) && g_sfx_count < 1024) {
            if (has_ext(ent->d_name, "wav"))
                snprintf(g_sfx_names[g_sfx_count++], sizeof(g_sfx_names[0]),
                         "%s/%s", bank->d_name, ent->d_name);
        }
        closedir(bd);
    }
    closedir(d);
    qsort(g_sfx_names, g_sfx_count, sizeof(g_sfx_names[0]), cmp_str);
    return g_sfx_count;
}

static void make_label(const char *path, char *out, size_t size)
{
    size_t n = 0;

    for (; *path && n + 1 < size; path++) {
        char c = *path;
        if (c == '_' || c == '/' || c == '.')
            c = ' ';
        out[n++] = (char)toupper((unsigned char)c);
    }
    out[n] = '\0';
}

/* lê um WAV e converte para S16 mono (dst_rate 0 = mantém a taxa original) */
/* WAV/PCM buffers are capped to keep malformed or huge assets bounded on Switch. */
#define LV_AUDIO_MAX_BUFFER_BYTES (64u * 1024u * 1024u)

/* lê um WAV e converte para S16 mono (dst_rate 0 = mantém a taxa original) */
static int load_audio(const char *path, Uint8 **out_pcm, Uint32 *out_len,
                      int *out_rate, int dst_rate)
{
    SDL_AudioSpec spec;
    Uint8 *source = NULL;
    Uint8 *converted = NULL;
    Uint32 source_len = 0;
    Uint32 converted_len = 0;
    SDL_AudioCVT cvt;
    int target_rate;
    int needed;
    size_t capacity;

    if (!path || !out_pcm || !out_len || !out_rate)
        return 0;

    *out_pcm = NULL;
    *out_len = 0;
    *out_rate = 0;

    if (!SDL_LoadWAV(path, &spec, &source, &source_len)) {
        SDL_Log("SDL_LoadWAV(%s): %s", path, SDL_GetError());
        return 0;
    }

    target_rate = dst_rate > 0 ? dst_rate : spec.freq;
    if (spec.freq <= 0 || target_rate <= 0 || source_len == 0 ||
        source_len > INT_MAX || source_len > LV_AUDIO_MAX_BUFFER_BYTES) {
        SDL_Log("WAV invalido ou acima do limite (%s, %u bytes, %d Hz)",
                path, source_len, spec.freq);
        SDL_FreeWAV(source);
        return 0;
    }

    needed = SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                              AUDIO_S16SYS, 1, target_rate);
    if (needed < 0) {
        SDL_Log("SDL_BuildAudioCVT(%s): %s", path, SDL_GetError());
        SDL_FreeWAV(source);
        return 0;
    }

    if (needed == 0) {
        capacity = source_len;
        if (capacity > LV_AUDIO_MAX_BUFFER_BYTES || (capacity & 1u) != 0) {
            SDL_Log("WAV PCM alinhamento/tamanho invalido: %s", path);
            SDL_FreeWAV(source);
            return 0;
        }
        converted = SDL_malloc(capacity);
        if (converted)
            memcpy(converted, source, capacity);
        converted_len = source_len;
    } else {
        if (cvt.len_mult <= 0 ||
            (size_t)source_len > ((size_t)-1) / (size_t)cvt.len_mult) {
            SDL_Log("fator de conversao WAV invalido: %s", path);
            SDL_FreeWAV(source);
            return 0;
        }

        capacity = (size_t)source_len * (size_t)cvt.len_mult;
        if (capacity == 0 || capacity > LV_AUDIO_MAX_BUFFER_BYTES ||
            capacity > INT_MAX) {
            SDL_Log("WAV convertido excederia o limite (%s, %lu bytes)",
                    path, (unsigned long)capacity);
            SDL_FreeWAV(source);
            return 0;
        }

        cvt.len = (int)source_len;
        cvt.buf = SDL_malloc(capacity);
        if (!cvt.buf) {
            SDL_Log("sem memoria para converter WAV: %s", path);
            SDL_FreeWAV(source);
            return 0;
        }
        memcpy(cvt.buf, source, source_len);

        if (SDL_ConvertAudio(&cvt) < 0 || cvt.len_cvt <= 0 ||
            cvt.len_cvt > (int)capacity || (cvt.len_cvt & 1) != 0) {
            SDL_Log("SDL_ConvertAudio(%s): conversao falhou (%s)",
                    path, SDL_GetError());
            SDL_free(cvt.buf);
            SDL_FreeWAV(source);
            return 0;
        }

        converted = cvt.buf;
        converted_len = (Uint32)cvt.len_cvt;
    }

    SDL_FreeWAV(source);
    if (!converted || converted_len == 0 ||
        converted_len > LV_AUDIO_MAX_BUFFER_BYTES ||
        (converted_len & 1u) != 0) {
        SDL_free(converted);
        return 0;
    }

    *out_pcm = converted;
    *out_len = converted_len;
    *out_rate = target_rate;
    return 1;
}

static void audio_callback(void *userdata, Uint8 *stream, int len)
{
    Sint16 *out = (Sint16 *)stream;
    int n = len / 2;
    int i, v;

    (void)userdata;
    for (i = 0; i < n; i++) {
        Sint16 m = 0;
        if (g_movie_active && g_movie.pcm) {
            if (g_movie_pos < g_movie.len / 2)
                m = ((const Sint16 *)g_movie.pcm)[g_movie_pos++];
            else
                g_movie_active = 0;
        } else if (!g_music_paused && g_music.pcm && g_music.len) {
            size_t samples = g_music.len / 2;
            if (g_music_pos >= samples)
                g_music_pos = 0;
            m = ((const Sint16 *)g_music.pcm)[g_music_pos++];
        }
        out[i] = m;
    }
    for (v = 0; v < MAX_VOICES; v++) {
        Voice *vo = &g_voices[v];
        if (!vo->active)
            continue;
        for (i = 0; i < n && vo->pos < vo->len; i++, vo->pos++) {
            int mix = out[i] + vo->buf[vo->pos];
            if (mix > 32767)
                mix = 32767;
            else if (mix < -32768)
                mix = -32768;
            out[i] = (Sint16)mix;
        }
        if (vo->pos >= vo->len)
            vo->active = 0;
    }
}

static int open_audio(int rate)
{
    SDL_AudioSpec want, have;

    SDL_zero(want);
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = audio_callback;
    g_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_audio) {
        SDL_Log("SDL_OpenAudioDevice: %s", SDL_GetError());
        return 0;
    }
    g_audio_rate = have.freq;
    SDL_Log("audio: pedido %d Hz mono S16, obtido %d Hz %d ch formato 0x%x",
            rate, have.freq, have.channels, have.format);
    SDL_PauseAudioDevice(g_audio, 0);
    return 1;
}

static void play_music(int idx)
{
    char path[512];
    Uint8 *pcm = NULL;
    Uint8 *old_pcm;
    Uint32 len = 0;
    int rate = 0;
    int target_rate;

    if (idx < 0 || idx >= g_track_count)
        return;

    snprintf(path, sizeof(path), "%s/assets/music/%s", g_root, g_track_names[idx]);

    /*
     * Keep the currently open device at one rate. New tracks are converted
     * before publication, so the callback never sees a device/track mismatch.
     */
    target_rate = g_audio ? g_audio_rate : 0;
    if (!load_audio(path, &pcm, &len, &rate, target_rate)) {
        SDL_Log("falha ao carregar/converter %s", path);
        return;
    }

    /*
     * Swap the active pointer and its cursor while the callback is stopped.
     * Free the old buffer only after unlocking: the callback can then observe
     * only the new pointer, never freed memory.
     */
    if (g_audio)
        SDL_LockAudioDevice(g_audio);

    old_pcm = g_music.pcm;
    g_music.pcm = pcm;
    g_music.len = len;
    g_music.rate = rate;
    g_music_pos = 0;
    g_music_paused = 0;
    g_music_index = idx;

    if (g_audio)
        SDL_UnlockAudioDevice(g_audio);

    SDL_free(old_pcm);

    /* No device existed yet; open it only after a valid track is installed. */
    if (!g_audio && !open_audio(rate))
        SDL_Log("musica carregada, mas dispositivo de audio indisponivel");

    SDL_Log("musica %d/%d: %s (%d Hz)", idx + 1, g_track_count,
            g_track_names[idx], rate);
}

static int g_sfx_land = -1;
static int g_sfx_hit = -1;
static int g_sfx_pickup = -1;
static int g_sfx_sword = -1;

static int sfx_by_name(const char *needle)
{
    int i;

    for (i = 0; i < g_sfx_count; i++)
        if (strstr(g_sfx_names[i], needle))
            return i;
    return -1;
}

static void play_sfx(int idx)
{
    char path[768];
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    int v;

    if (idx < 0 || idx >= g_sfx_count || !g_audio)
        return;
    snprintf(path, sizeof(path), "%s/assets/sfx/%s", g_root, g_sfx_names[idx]);
    if (!load_audio(path, &pcm, &len, &rate, g_audio_rate)) {
        SDL_Log("falha ao carregar %s", path);
        return;
    }
    SDL_LockAudioDevice(g_audio);
    for (v = 0; v < MAX_VOICES; v++)
        if (!g_voices[v].active)
            break;
    if (v < MAX_VOICES) {
        Voice *vo = &g_voices[v];
        SDL_free(vo->buf);
        vo->buf = (Sint16 *)pcm;
        vo->len = len / 2;
        vo->pos = 0;
        vo->active = 1;
        pcm = NULL;
    }
    SDL_UnlockAudioDevice(g_audio);
    SDL_free(pcm);
    make_label(g_sfx_names[idx], g_sfx_label, sizeof(g_sfx_label));
    SDL_Log("sfx %d/%d: %s", idx + 1, g_sfx_count, g_sfx_names[idx]);
}

/* ---------------------------------------------------------------- sprites */

typedef struct {
    SDL_Texture *texture;
    int frame_w, frame_h, frame_count;
    char name[64];
} SpriteStrip;

static char g_sprite_names[16][256];
static int g_sprite_count;
static SpriteStrip g_chars[16];
static int g_char_count;
static int g_moving;
static SDL_RendererFlip g_facing = SDL_FLIP_NONE;

static int list_sprites(void)
{
    char dir[512];
    DIR *d;
    struct dirent *ent;

    snprintf(dir, sizeof(dir), "%s/assets/sprites", g_root);
    d = opendir(dir);
    if (!d)
        return 0;
    while ((ent = readdir(d)) && g_sprite_count < 16) {
        if (has_ext(ent->d_name, "lsp2"))
            snprintf(g_sprite_names[g_sprite_count++], sizeof(g_sprite_names[0]),
                     "%s", ent->d_name);
    }
    closedir(d);
    qsort(g_sprite_names, g_sprite_count, sizeof(g_sprite_names[0]), cmp_str);
    return g_sprite_count;
}

static void load_sprites(SDL_Renderer *renderer)
{
    int i;

    for (i = 0; i < g_sprite_count && g_char_count < 16; i++) {
        char path[768];
        size_t size = 0;
        Uint8 *data;
        Uint16 fw, fh, fc;
        SpriteStrip *s = &g_chars[g_char_count];

        if (SDL_strlcpy(path, g_root, sizeof(path)) >= sizeof(path) ||
            SDL_strlcat(path, "/assets/sprites/", sizeof(path)) >= sizeof(path) ||
            SDL_strlcat(path, g_sprite_names[i], sizeof(path)) >= sizeof(path)) {
            SDL_Log("caminho de sprite excede o limite: %s", g_sprite_names[i]);
            continue;
        }
        data = (Uint8 *)SDL_LoadFile(path, &size);
        if (!data)
            continue;
        if (size < 12 || memcmp(data, "LSP2", 4) != 0) {
            SDL_free(data);
            continue;
        }
        fw = rd16(data + 4);
        fh = rd16(data + 6);
        fc = rd16(data + 8);
        if (fw == 0 || fh == 0 || fc == 0 || size < 12 + (size_t)fw * fh * 4 * fc) {
            SDL_free(data);
            continue;
        }
        s->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                       SDL_TEXTUREACCESS_STATIC, fw, fh * fc);
        if (s->texture) {
            SDL_SetTextureBlendMode(s->texture, SDL_BLENDMODE_BLEND);
            SDL_UpdateTexture(s->texture, NULL, data + 12, fw * 4);
            s->frame_w = fw;
            s->frame_h = fh;
            s->frame_count = fc;
            {
                size_t name_len = strlen(g_sprite_names[i]);
                if (name_len >= sizeof(s->name))
                    name_len = sizeof(s->name) - 1;
                memcpy(s->name, g_sprite_names[i], name_len);
                s->name[name_len] = '\0';
            }
            g_char_count++;
            SDL_Log("sprite %d: %s (%dx%d, %d quadros)", g_char_count,
                    g_sprite_names[i], fw, fh, fc);
        }
        SDL_free(data);
    }
}

/* --------------------------------------------------------------- entities */

typedef struct {
    SDL_Texture *texture;
    int w, h;
    int role;
    int low_confidence;
} EntitySprite;

enum { ROLE_OTHER, ROLE_ITEM, ROLE_DOOR, ROLE_NPC, ROLE_ENEMY, ROLE_INTERACT,
       ROLE_PLATFORM, ROLE_TILE, ROLE_BLOCK, ROLE_BOMB, ROLE_PROJECTILE,
       ROLE_HAZARD, ROLE_CHARACTER };

static int role_from_name(const char *name)
{
    static const char *names[] = {"other", "item", "door", "npc", "enemy",
                                  "interact", "platform", "tile", "block",
                                  "bomb", "projectile", "hazard", "character"};
    int i;

    for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++)
        if (strcmp(name, names[i]) == 0)
            return i;
    return ROLE_OTHER;
}

static EntitySprite g_entity_sprites[256];
static int g_entity_sprite_count;

static void load_entity_sprites(SDL_Renderer *renderer)
{
    char path[512];
    char *text, *line;
    size_t size = 0;

    snprintf(path, sizeof(path), "%s/assets/entities/entities.txt", g_root);
    text = (char *)SDL_LoadFile(path, &size);
    if (!text)
        return;
    line = text;
    while (line && *line) {
        char *eol = strchr(line, '\n');
        if (eol)
            *eol = '\0';
        if (line[0] && line[0] != '#') {
            int kind, w, h;
            char file[64];
            char role[24] = "other";
            char conf[8] = "high";
            if (sscanf(line, "%d\t%63[^\t]\t%d\t%d\t%23s\t%7s", &kind, file, &w, &h, role, conf) >= 4 &&
                kind >= 0 && kind < 256) {
                char fpath[512];
                size_t fsize = 0;
                Uint8 *data;
                snprintf(fpath, sizeof(fpath), "%s/assets/entities/%s", g_root, file);
                data = (Uint8 *)SDL_LoadFile(fpath, &fsize);
                if (data && fsize >= (size_t)w * h * 4) {
                    SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                                         SDL_TEXTUREACCESS_STATIC, w, h);
                    if (tex) {
                        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
                        SDL_UpdateTexture(tex, NULL, data, w * 4);
                        g_entity_sprites[kind].texture = tex;
                        g_entity_sprites[kind].w = w;
                        g_entity_sprites[kind].h = h;
                        g_entity_sprites[kind].role = role_from_name(role);
                        g_entity_sprites[kind].low_confidence = (strcmp(conf, "low") == 0);
                        g_entity_sprite_count++;
                    }
                }
                SDL_free(data);
            }
        }
        line = eol ? eol + 1 : NULL;
    }
    SDL_free(text);
    SDL_Log("entidades com sprite: %d", g_entity_sprite_count);
}

/* -------------------------------------------------------------------- ui */

static EntitySprite g_ui_logo;
static EntitySprite g_ui_cursor;
static int g_menu;

static void load_ui(SDL_Renderer *renderer)
{
    char path[512], *text, *line;
    size_t size = 0;

    snprintf(path, sizeof(path), "%s/assets/ui/ui.txt", g_root);
    text = (char *)SDL_LoadFile(path, &size);
    if (!text)
        return;
    line = text;
    while (line && *line) {
        char *eol = strchr(line, '\n');
        if (eol)
            *eol = '\0';
        if (line[0] && line[0] != '#') {
            char name[32], file[64];
            int w, h;
            if (sscanf(line, "%31[^\t]\t%63[^\t]\t%d\t%d", name, file, &w, &h) == 4) {
                char fpath[512];
                size_t fsize = 0;
                Uint8 *data;
                snprintf(fpath, sizeof(fpath), "%s/assets/ui/%s", g_root, file);
                data = (Uint8 *)SDL_LoadFile(fpath, &fsize);
                if (data && fsize >= (size_t)w * h * 4) {
                    SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                                         SDL_TEXTUREACCESS_STATIC, w, h);
                    if (tex) {
                        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
                        SDL_UpdateTexture(tex, NULL, data, w * 4);
                        if (strcmp(name, "logo") == 0) {
                            g_ui_logo.texture = tex;
                            g_ui_logo.w = w;
                            g_ui_logo.h = h;
                        } else if (strcmp(name, "cursor") == 0) {
                            g_ui_cursor.texture = tex;
                            g_ui_cursor.w = w;
                            g_ui_cursor.h = h;
                        }
                    }
                }
                SDL_free(data);
            }
        }
        line = eol ? eol + 1 : NULL;
    }
    SDL_free(text);
    SDL_Log("ui: logo=%d cursor=%d", g_ui_logo.texture != NULL, g_ui_cursor.texture != NULL);
}

/* -------------------------------------------------------------------- HUD */

/* Layout nativo do HUD SNES: 256x48. Segue o hud.cpp do AmiVikings2
 * (MPL-2.0) e foi conferido contra um frame dump do jogo:
 * retratos 32x24 em x = 16 + 72*i, y = 16; itens 16x16 em 2x2 a direita;
 * lixeira em x = 224. PROTOTIPO: o codigo 65816 original ainda nao foi
 * desassemblado para confirmar cada coordenada. */
#define HUD_NATIVE_W 256
#define HUD_NATIVE_H 48
#define HUD_SCALE 4
#define HUD_PORTRAIT_W 32
#define HUD_PORTRAIT_H 24
#define HUD_ITEM_SIZE 16
#define HUD_BOX_STRIDE 72
#define HUD_PORTRAIT_X 16
#define HUD_PORTRAIT_Y 16
#define HUD_TRASH_X 224

typedef struct {
    SDL_Texture *texture;
    int w, h;
    int frames, frame_h;
    char name[16];
} HudPart;

static HudPart g_hud_parts[8];
static int g_hud_part_count;
static int g_bar_bottom;  /* barra do HUD na parte de baixo */

static HudPart *hud_part(const char *name)
{
    int i;

    for (i = 0; i < g_hud_part_count; i++)
        if (strcmp(g_hud_parts[i].name, name) == 0)
            return &g_hud_parts[i];
    return NULL;
}

static void load_hud(SDL_Renderer *renderer)
{
    char path[512];
    char *text, *line;
    size_t size = 0;

    snprintf(path, sizeof(path), "%s/assets/hud/hud.txt", g_root);
    text = (char *)SDL_LoadFile(path, &size);
    if (!text)
        return;
    line = text;
    while (line && *line) {
        char *eol = strchr(line, '\n');
        char name[16], file[32];
        int w, h, frames = 0, frame_h = 0;
        if (eol)
            *eol = '\0';
        if (line[0] && line[0] != '#' &&
            sscanf(line, "%15s %d %d %31s %d %d", name, &w, &h, file, &frames, &frame_h) >= 4 &&
            g_hud_part_count < (int)(sizeof(g_hud_parts) / sizeof(g_hud_parts[0]))) {
            char fpath[512];
            size_t fsize = 0;
            Uint8 *data;
            snprintf(fpath, sizeof(fpath), "%s/assets/hud/%s", g_root, file);
            data = (Uint8 *)SDL_LoadFile(fpath, &fsize);
            if (data && fsize >= (size_t)w * h * 4) {
                HudPart *p = &g_hud_parts[g_hud_part_count];
                p->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                              SDL_TEXTUREACCESS_STATIC, w, h);
                if (p->texture) {
                    SDL_SetTextureBlendMode(p->texture, SDL_BLENDMODE_BLEND);
                    SDL_UpdateTexture(p->texture, NULL, data, w * 4);
                    p->w = w;
                    p->h = h;
                    p->frames = frames;
                    p->frame_h = frame_h;
                    snprintf(p->name, sizeof(p->name), "%s", name);
                    g_hud_part_count++;
                }
            }
            SDL_free(data);
        }
        line = eol ? eol + 1 : NULL;
    }
    SDL_free(text);
    SDL_Log("hud: %d partes", g_hud_part_count);
}

/* y da barra do HUD em pixels de tela (topo ou embaixo). */
static int hud_bar_y(void)
{
    return g_bar_bottom ? SCREEN_H - HUD_NATIVE_H * HUD_SCALE : 0;
}

/* x da barra: 4x de 256 = 1024, centralizado nos 1280. */
static int hud_x0(void)
{
    return (SCREEN_W - HUD_NATIVE_W * HUD_SCALE) / 2;
}

/* Retrato do atlas: 0..4 ativos, 5..9 inativos, 10..14 mortos (ordem do
 * asset: erik, baelog, olaf, fang, scorch). */
static int hud_portrait_frame(int viking, int state)
{
    return state * 5 + viking;
}

/* Canto superior esquerdo do slot no espaco nativo do HUD. */
static void hud_slot_pos(int viking, int slot, int *x, int *y)
{
    *x = HUD_PORTRAIT_X + HUD_PORTRAIT_W + HUD_BOX_STRIDE * viking + (slot & 1) * HUD_ITEM_SIZE;
    *y = HUD_PORTRAIT_Y + (slot >> 1) * HUD_ITEM_SIZE;
}

/* Fonte do icone na folha 96x96 (6 icones por linha). */
static void hud_icon_src(int icon, SDL_Rect *r)
{
    r->x = (icon % 6) * HUD_ITEM_SIZE;
    r->y = (icon / 6) * HUD_ITEM_SIZE;
    r->w = HUD_ITEM_SIZE;
    r->h = HUD_ITEM_SIZE;
}

/* --------------------------------------------------------------- physics */

#define PLAYER_W 12
#define PLAYER_H 20

#define VIKING_COUNT 3

typedef struct {
    int x, y;
    int vy;
    int on_ground;
    int strip; /* índice em g_chars, -1 = sem sprite */
    int hp;
    int spawn_x, spawn_y;
    Uint32 invuln; /* ms até poder tomar dano de novo */
} VPlayer;

static VPlayer g_vikings[VIKING_COUNT];
static AbilityState g_abilities[VIKING_COUNT];
static int g_active;

/* highest (smallest y) walkable surface in a pixel column between y0 and y1 */
static int highest_surface(LevelInfo *lv, int px, int y0, int y1)
{
    return lv_physics_highest_surface(lv->attrs, lv->map_w, lv->map_h,
                                      lv->tile_px, px, y0, y1);
}

static int strip_by_name(const char *name)
{
    int i;

    for (i = 0; i < g_char_count; i++)
        if (strncmp(g_chars[i].name, name, strlen(name)) == 0)
            return i;
    return -1;
}

static int strip_for_type(int param1)
{
    if (param1 == 2087)
        return strip_by_name("erik");
    if (param1 == 2093)
        return strip_by_name("baelog");
    if (param1 == 2095)
        return strip_by_name("olaf");
    return -1;
}

static int floor_spawn_y(LevelInfo *lv, int cx)
{
    return lv_physics_floor_spawn_y(lv->attrs, lv->map_w, lv->map_h,
                                    lv->tile_px, lv->height, cx, PLAYER_H);
}

static void viking_place(LevelInfo *lv, VPlayer *p, int x, int y)
{
    p->x = x;
    p->y = y;
    p->vy = 0;
    p->on_ground = 0;
    if (p->x < 0)
        p->x = 0;
    if (p->x > lv->width - PLAYER_W)
        p->x = lv->width - PLAYER_W;
    if (p->y < 0)
        p->y = 0;
}

/* Posiciona os três vikings: usa os objetos de spawn do jogo
 * (param1 2087/2093/2095, slot = kind) e cai no piso central para os demais. */
static void players_spawn(LevelInfo *lv)
{
    int cx = lv->width / 2;
    int i;

    for (i = 0; i < VIKING_COUNT; i++) {
        static const char *slot_names[VIKING_COUNT] = {"erik", "baelog", "olaf"};
        g_vikings[i].strip = strip_by_name(slot_names[i]);
        g_vikings[i].x = cx - PLAYER_W / 2 + (i - 1) * 24;
        g_vikings[i].y = floor_spawn_y(lv, cx);
        g_vikings[i].vy = 0;
        g_vikings[i].on_ground = 0;
    }
    for (i = 0; i < lv->object_count; i++) {
        LevelObject *o = &lv->objects[i];
        int slot, strip;

        if (o->y < 0)
            continue;
        strip = strip_for_type(o->param1);
        if (strip < 0)
            continue;
        slot = (o->kind < VIKING_COUNT) ? (int)o->kind : 0;
        viking_place(lv, &g_vikings[slot],
                     o->x - PLAYER_W / 2, o->y - PLAYER_H / 2);
        g_vikings[slot].strip = strip;
    }
    for (i = 0; i < VIKING_COUNT; i++) {
        g_vikings[i].hp = 3;
        g_vikings[i].invuln = 0;
        g_vikings[i].spawn_x = g_vikings[i].x;
        g_vikings[i].spawn_y = g_vikings[i].y;
        ability_reset(&g_abilities[i], i);
    }
}

static void player_update(LevelInfo *lv, VPlayer *p, int dx, int jump_impulse, int height){
    int feet = p->y + height;

    /* horizontal */
    if (dx) {
        int nx = p->x + dx;
        int probe = dx > 0 ? nx + PLAYER_W - 1 : nx;
        int surface = highest_surface(lv, probe, p->y, feet - 1);
        if (surface >= feet) {
            p->x = nx;
        } else if (feet - surface <= 6) { /* degrau/rampa: sobe */
            p->x = nx;
            p->y = surface - height;
        }
    }

    /* vertical */
    p->vy += 1;
    if (p->vy > 8)
        p->vy = 8;
    if (jump_impulse && p->on_ground) {
        p->vy = -jump_impulse;
        p->on_ground = 0;
    }
    if (p->vy > 0) {
        int ny = p->y + p->vy;
        int bottom = ny + height;
        int col;
        int best = 0x7FFFFFFF;
        for (col = p->x; col < p->x + PLAYER_W; col += 4) {
            int s = highest_surface(lv, col, feet, bottom);
            if (s < best)
                best = s;
        }
        if (bottom > best) {
            if (p->vy > 4 && g_sfx_land >= 0)
                play_sfx(g_sfx_land);
            p->y = best - height;
            p->vy = 0;
            p->on_ground = 1;
        } else {
            p->y = ny;
            p->on_ground = 0;
        }
    } else if (p->vy < 0) {
        p->y += p->vy;
        if (p->y < 0) {
            p->y = 0;
            p->vy = 0;
        }
        p->on_ground = 0;
    }

    if (p->x < 0)
        p->x = 0;
    if (p->x > lv->width - PLAYER_W)
        p->x = lv->width - PLAYER_W;
    if (p->y > lv->height) /* caiu do mapa */
        viking_place(lv, p, lv->width / 2 - PLAYER_W / 2, floor_spawn_y(lv, lv->width / 2));
}

/* ------------------------------------------------------------------- font */

/* índice do glifo -> caractere (codificação de texto do jogo, derivada do
 * AmiVikings2, MPL-2.0) */
static const char GLYPH_TO_CHAR[] = {
    '\x00', '\x01', '\x02', '\x03', '\x04', '\x05', '\x06', '\x07',
    '\x08', '\x09', '\x0A', '\x0B', '\x0C', ' ', ' ', ' ',
    ' ', '!', '"', '\x0D', '\x0E', '\x0F', '\x10', '\'',
    '(', ')', '\x11', '+', ',', '-', '.', '/',
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', ':', ';', '\x12', '\x13', '\x14', '?',
    '\x15', 'A', 'B', 'C', 'D', 'E', 'F', 'G',
    'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
    'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W',
    'X', 'Y', 'Z', '\x16', '\x17', '\x18', '\x19', '\x1A'
};

static Uint8 g_char_to_glyph[128];

static void build_char_map(void)
{
    int i;

    for (i = 0; i < 128; i++)
        g_char_to_glyph[i] = 47; /* '?' */
    for (i = 0; i < (int)sizeof(GLYPH_TO_CHAR); i++)
        g_char_to_glyph[(unsigned char)GLYPH_TO_CHAR[i]] = (Uint8)i;
}

static SDL_Texture *g_font;
static int g_font_count;

static void load_font(SDL_Renderer *renderer)
{
    char path[512];
    size_t size = 0;
    Uint8 *data;
    Uint16 fw, fh, count;

    snprintf(path, sizeof(path), "%s/assets/font.lft2", g_root);
    data = (Uint8 *)SDL_LoadFile(path, &size);
    if (!data)
        return;
    if (size < 12 || memcmp(data, "LFT2", 4) != 0) {
        SDL_free(data);
        return;
    }
    fw = rd16(data + 4);
    fh = rd16(data + 6);
    count = rd16(data + 8);
    if (fw == 8 && fh == 8 && count > 0 && size >= 12 + (size_t)fw * fh * 4 * count) {
        g_font = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                   SDL_TEXTUREACCESS_STATIC, fw * count, fh);
        if (g_font) {
            SDL_SetTextureBlendMode(g_font, SDL_BLENDMODE_BLEND);
            SDL_UpdateTexture(g_font, NULL, data + 12, fw * count * 4);
            g_font_count = count;
            SDL_Log("fonte: %d glifos", count);
        }
    }
    SDL_free(data);
}

static void draw_text(SDL_Renderer *renderer, int x, int y, int scale, const char *text)
{
    int i;

    if (!g_font)
        return;
    for (i = 0; text[i]; i++) {
        int c = (unsigned char)text[i];
        int g;
        SDL_Rect src, dst;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        g = (c < 128) ? g_char_to_glyph[c] : 47;
        if (g >= g_font_count)
            g = 47;
        src.x = g * 8;
        src.y = 0;
        src.w = 8;
        src.h = 8;
        dst.x = x + i * 8 * scale;
        dst.y = y;
        dst.w = 8 * scale;
        dst.h = 8 * scale;
        SDL_RenderCopy(renderer, g_font, &src, &dst);
    }
}

static void level_caption(int idx, char *buf, size_t size)
{
    const char *s = g_levels[idx].short_name;
    size_t n = 0;

    for (; *s && n + 1 < size; s++)
        buf[n++] = (*s == '_') ? ' ' : (char)toupper((unsigned char)*s);
    buf[n] = '\0';
}

/* ------------------------------------------------------------------- texts */

typedef struct {
    int index;
    int box_w, box_h;
    char *text;
} GameText;

static GameText *g_texts;
static int g_text_count;
static int g_message = -1;  /* posição do texto aberto */
static int g_near_box = -1; /* objeto InfoBox ao alcance */
static int g_show_objects; /* overlay de depuração dos objetos */
static int g_fly;         /* modo de depuracao: voo livre (botao R3) */
static int g_inv_kinds[VIKING_COUNT][4];
static int g_inv_count[VIKING_COUNT];
static int g_inv_sel[VIKING_COUNT];

static void load_texts(void)
{
    char path[512];
    size_t size = 0;
    Uint8 *data;
    int count, i;
    size_t off;

    snprintf(path, sizeof(path), "%s/assets/texts.txt2", g_root);
    data = (Uint8 *)SDL_LoadFile(path, &size);
    if (!data)
        return;
    if (size < 6 || memcmp(data, "TXT2", 4) != 0) {
        SDL_free(data);
        return;
    }
    count = rd16(data + 4);
    g_texts = SDL_calloc(count, sizeof(GameText));
    if (!g_texts) {
        SDL_free(data);
        return;
    }
    off = 6;
    for (i = 0; i < count && off + 8 <= size; i++) {
        int idx = rd16(data + off);
        int bw = (Sint16)rd16(data + off + 2);
        int bh = (Sint16)rd16(data + off + 4);
        int len = rd16(data + off + 6);
        off += 8;
        if (off + len > size)
            break;
        g_texts[i].index = idx;
        g_texts[i].box_w = bw;
        g_texts[i].box_h = bh;
        g_texts[i].text = SDL_malloc(len + 1);
        if (g_texts[i].text) {
            memcpy(g_texts[i].text, data + off, len);
            g_texts[i].text[len] = '\0';
        }
        off += len;
        g_text_count++;
    }
    SDL_free(data);
    SDL_Log("textos: %d", g_text_count);
}

static int text_pos_by_index(int index)
{
    int i;

    for (i = 0; i < g_text_count; i++)
        if (g_texts[i].index == index)
            return i;
    return -1;
}

/* Id do texto de um objeto, conforme a auditoria dos campos:
 * kind 29/30 -> param2 integral; kind 31 -> byte baixo de param2;
 * kind 21/24 e 36 -> nao interpretar como texto (desconhecido). */
static int object_text_id(const LevelObject *o)
{
    if (o->param1 == 2087 || o->param1 == 2093 || o->param1 == 2095)
        return -1; /* spawns de viking */
    if (o->kind == 29 || o->kind == 30)
        return o->param2;
    if (o->kind == 31)
        return o->param2 & 0xFF;
    return -1;
}

/* Primeiro comportamento concreto confirmado pela matriz: kind 29 é a chave
 * visual e param1 32 é a classe de item correspondente. Outros tipos ainda
 * não entram neste caminho até terem evidência equivalente. */
static int entity_is_key(const Entity *e)
{
    return e && e->active && e->def.kind == 29 && e->def.param1 == 32;
}

/* abre/fecha a mensagem do InfoBox ao alcance */
static void operate(LevelInfo *lv)
{
    (void)lv;
    if (g_message >= 0) {
        g_message = -1;
        return;
    }
    if (g_near_box >= 0 && g_near_box < g_entity_count)
    {
        Entity *e = &g_entities[g_near_box];
        if (entity_is_key(e)) {
            e->active = 0;
            g_key_count++;
            if (g_sfx_count) {
                int pickup = sfx_by_name("pickup");
                if (pickup >= 0)
                    play_sfx(pickup);
            }
            return;
        }
        if (e->text_pos >= 0)
            g_message = e->text_pos;
    }
}

/* Atualiza uma entidade de runtime. O papel vem do asset associado ao kind
 * (heuristica do exportador); param1 seleciona a classe. */
enum { ENT_NONE, ENT_TAKEN, ENT_EXIT, ENT_HIT };

static int entity_update(Entity *e, int role, int low_confidence, int px, int py)
{
    int hw, hh;

    if (!e->active)
        return ENT_NONE;
    if (low_confidence)
        return ENT_NONE; /* mapeamento visual fraco: desenha, mas nunca age */
    if (e->def.param1 == 2087 || e->def.param1 == 2093 || e->def.param1 == 2095)
        return ENT_NONE; /* spawns de viking */
    hw = e->def.w > 0 ? e->def.w : 8;
    hh = e->def.h > 0 ? e->def.h : 8;
    if (abs(px - e->def.x) > hw + PLAYER_W / 2 ||
        abs(py - e->def.y) > hh + PLAYER_H / 2)
        return ENT_NONE;
    if (role == ROLE_ITEM)
        return ENT_TAKEN;
    if (role == ROLE_DOOR)
        return ENT_EXIT;
    if (role == ROLE_ENEMY)
        return ENT_HIT;
    return ENT_NONE;
}

/* Espada/braco do Baelog: so atinge inimigos com mapeamento confiavel.
 * range vem da habilidade (espada curta no B, braco bionico longo no Y). */
static int sword_attack(int px, int py, int range)
{
    int i;

    for (i = 0; i < g_entity_count; i++) {
        Entity *e = &g_entities[i];
        int role, low;

        if (!e->active)
            continue;
        role = (e->def.kind >= 0 && e->def.kind < 256)
                   ? g_entity_sprites[e->def.kind].role : ROLE_OTHER;
        low = (e->def.kind >= 0 && e->def.kind < 256)
                  ? g_entity_sprites[e->def.kind].low_confidence : 0;
        if (role != ROLE_ENEMY || low)
            continue;
        if (abs(e->def.x - px) < range && abs(e->def.y - py) < range) {
            e->active = 0;
            if (g_sfx_sword >= 0)
                play_sfx(g_sfx_sword);
            return 1;
        }
    }
    return 0;
}

/* Monta a lista de entidades de runtime a partir dos objetos do nivel. */
static void entities_from_level(LevelInfo *lv)
{
    int i;

    SDL_free(g_entities);
    g_entities = SDL_calloc(lv->object_count ? lv->object_count : 1, sizeof(Entity));
    g_entity_count = 0;
    g_near_box = -1; /* indice da fase anterior nao vale na nova lista */
    g_key_count = 0;
    if (!g_entities)
        return;
    for (i = 0; i < lv->object_count; i++) {
        int text = object_text_id(&lv->objects[i]);
        Entity *e = &g_entities[g_entity_count++];
        e->def = lv->objects[i];
        e->active = 1;
        e->text_pos = text >= 0 ? text_pos_by_index(text) : -1;
    }
    SDL_Log("entidades de runtime: %d", g_entity_count);
}

static void draw_message(SDL_Renderer *renderer)
{
    const GameText *t;
    SDL_Rect box;
    const char *p;
    int line_y;
    int chars_w, lines_h;

    if (g_message < 0 || g_message >= g_text_count)
        return;
    t = &g_texts[g_message];
    if (!t->text)
        return;
    chars_w = t->box_w > 0 ? t->box_w : 30;
    lines_h = t->box_h > 0 ? t->box_h : 6;
    box.w = chars_w * 16 + 32;
    box.h = lines_h * 20 + 24;
    if (box.w > SCREEN_W - 32)
        box.w = SCREEN_W - 32;
    if (box.h > SCREEN_H - 160)
        box.h = SCREEN_H - 160;
    box.x = (SCREEN_W - box.w) / 2;
    box.y = SCREEN_H - 40 - box.h;
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
    SDL_RenderDrawRect(renderer, &box);
    line_y = box.y + 16;
    p = t->text;
    while (*p && line_y < box.y + box.h - 24) {
        const char *eol = strchr(p, '\r');
        size_t n = eol ? (size_t)(eol - p) : strlen(p);
        char line[160];
        if (n >= sizeof(line))
            n = sizeof(line) - 1;
        memcpy(line, p, n);
        line[n] = '\0';
        draw_text(renderer, box.x + 16, line_y, 2, line);
        line_y += 20;
        p = eol ? eol + 1 : p + strlen(p);
    }
}

/* ------------------------------------------------------------ title screen */

#define STATE_COPYRIGHT 0
#define STATE_LOGO_A    1
#define STATE_LOGO_B    2
#define STATE_TITLE     3
#define STATE_MENU      4
#define STATE_GAME      5

static int g_state = STATE_COPYRIGHT;
static Uint32 g_state_start;
static int g_paused;      /* overlay de pausa durante o jogo */
static int g_inventory;   /* tela de inventario */
static int g_overlay_sel;
static LvPresentationConfig g_presentation;
/* Prevent self-tests from persisting temporary presentation settings. */
static int g_presentation_no_persist;

/* Select the opening sequence required by the active visual profile. */
static void request_opening(int *want_movie, int *want_snes_intro)
{
    if (want_movie)
        *want_movie = 0;
    if (want_snes_intro)
        *want_snes_intro = 0;

    /*
     * SNES Enhanced keeps the original SNES content. DOS FMV is eligible only
     * when the player explicitly enables the DOS opening in the Hybrid profile.
     */
    if (lv_presentation_opening_mode(&g_presentation) == LV_OPENING_DOS_FMV) {
        if (want_movie)
            *want_movie = 1;
    } else {
        if (want_snes_intro)
            *want_snes_intro = 1;
    }
}
static SDL_Texture *g_title_texture;
static LevelInfo g_title_info;
static SDL_Texture *g_logo_a_texture;
static LevelInfo g_logo_a_info;
static SDL_Texture *g_logo_b_texture;
static LevelInfo g_logo_b_info;

static void set_state(int state)
{
    g_state = state;
    g_state_start = SDL_GetTicks();
}

static void draw_text_centered(SDL_Renderer *renderer, int y, int scale, const char *text)
{
    int w = (int)strlen(text) * 8 * scale;

    draw_text(renderer, (SCREEN_W - w) / 2, y, scale, text);
}

static Uint32 g_title_start;
static Uint32 g_fade_start; /* inicio do fade dos vikings ao apertar Start */
static Uint32 g_menu_start; /* inicio da subida do logo no menu */

/*
 * Startup splash timing is independent of the gameplay tick. The exported
 * LSP2 strips contain many different actions; cycling the entire strip as a
 * single animation made the Vikings jump between unrelated combat poses.
 * The opening splash uses the first eight-frame movement cycle only.
 */
#define SPLASH_LOOP_FRAME_COUNT 8
#define SPLASH_FRAME_DURATION_MS 120
#define SPLASH_DROP_DURATION_MS 900
#define SPLASH_DROP_STAGGER_MS 90
#define SPLASH_DROP_HEIGHT 88

static int splash_frame_index(int total_frames, Uint32 elapsed_ms, int phase)
{
    int loop_frames = total_frames;
    Uint32 tick;

    if (loop_frames <= 0)
        return 0;
    if (loop_frames > SPLASH_LOOP_FRAME_COUNT)
        loop_frames = SPLASH_LOOP_FRAME_COUNT;
    if (phase < 0)
        phase = 0;

    tick = elapsed_ms / SPLASH_FRAME_DURATION_MS;
    return (int)((tick + (Uint32)phase) % (Uint32)loop_frames);
}

static void draw_splash_viking(SDL_Renderer *renderer, int strip_index,
                               int x, int y, int scale, int frame)
{
    SpriteStrip *s;
    SDL_Rect src, dst;

    if (strip_index < 0 || strip_index >= g_char_count || scale <= 0)
        return;

    s = &g_chars[strip_index];
    if (!s->texture || s->frame_w <= 0 || s->frame_h <= 0 ||
        s->frame_count <= 0)
        return;

    if (frame < 0)
        frame = 0;
    if (frame >= s->frame_count)
        frame %= s->frame_count;

    src.x = 0;
    src.y = frame * s->frame_h;
    src.w = s->frame_w;
    src.h = s->frame_h;
    dst.x = x;
    dst.y = y;
    dst.w = s->frame_w * scale;
    dst.h = s->frame_h * scale;
    SDL_RenderCopyEx(renderer, s->texture, &src, &dst, 0, NULL, SDL_FLIP_NONE);
}

typedef struct {
    int strip;
    int x;
    int y;
} SplashViking;

/*
 * The logo levels carry the same spawn records used by the playable trio.
 * Resolve param1 to the character and kind to the 0..2 slot, exactly as the
 * gameplay spawn path does. Invalid/duplicate slots are ignored.
 */
static int splash_viking_layout(const LevelInfo *li,
                                SplashViking actors[VIKING_COUNT])
{
    int i, count = 0;

    if (!li || !actors)
        return 0;

    for (i = 0; i < VIKING_COUNT; i++) {
        actors[i].strip = -1;
        actors[i].x = 0;
        actors[i].y = 0;
    }

    for (i = 0; i < li->object_count; i++) {
        const LevelObject *o = &li->objects[i];
        int strip, slot;

        if (o->y < 0 || o->kind >= VIKING_COUNT)
            continue;
        strip = strip_for_type(o->param1);
        if (strip < 0)
            continue;

        slot = (int)o->kind;
        if (actors[slot].strip >= 0)
            continue;

        actors[slot].strip = strip;
        actors[slot].x = o->x;
        actors[slot].y = o->y;
        count++;
    }

    return count;
}

static int splash_drop_offset(Uint32 actor_elapsed_ms, int scale)
{
    Uint32 remaining;
    Uint64 numerator;
    Uint64 denominator;

    if (actor_elapsed_ms >= SPLASH_DROP_DURATION_MS)
        return 0;

    remaining = SPLASH_DROP_DURATION_MS - actor_elapsed_ms;
    numerator = (Uint64)SPLASH_DROP_HEIGHT * (Uint64)scale *
                (Uint64)remaining * (Uint64)remaining;
    denominator = (Uint64)SPLASH_DROP_DURATION_MS *
                  (Uint64)SPLASH_DROP_DURATION_MS;
    return (int)(numerator / denominator);
}

static int splash_landing_bounce(Uint32 actor_elapsed_ms, int scale)
{
    Uint32 after_landing;
    Uint32 remaining;

    if (actor_elapsed_ms < SPLASH_DROP_DURATION_MS)
        return 0;
    after_landing = actor_elapsed_ms - SPLASH_DROP_DURATION_MS;
    if (after_landing >= 180)
        return 0;

    remaining = 180 - after_landing;
    return (int)(((Uint64)8 * (Uint64)scale *
                  (Uint64)after_landing * (Uint64)remaining) / 8100u);
}

static void draw_level_screen(SDL_Renderer *renderer, SDL_Texture *tex,
                              LevelInfo *li, int viking_y)
{
    SDL_Rect dst;
    SplashViking actors[VIKING_COUNT];
    Uint32 elapsed_ms = SDL_GetTicks() - g_state_start;
    int scale = 2;
    int has_background = 0;
    int has_layout = 0;
    int i;

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (tex && li && li->width > 0 && li->height > 0) {
        scale = SCREEN_W / li->width;
        if (SCREEN_H / li->height < scale)
            scale = SCREEN_H / li->height;
        if (scale < 1)
            scale = 1;
        dst.w = li->width * scale;
        dst.h = li->height * scale;
        dst.x = (SCREEN_W - dst.w) / 2;
        dst.y = (SCREEN_H - dst.h) / 2;
        SDL_RenderCopy(renderer, tex, NULL, &dst);
        has_background = 1;
    }

    /* -1 means a pure background screen (also used by SNES cutscenes). */
    if (viking_y < 0)
        return;

    if (has_background)
        has_layout = splash_viking_layout(li, actors) == VIKING_COUNT;

    for (i = 0; i < VIKING_COUNT; i++) {
        int strip, x, y, actor_scale;
        Uint32 actor_elapsed = elapsed_ms;
        int frame, drop_offset, bounce;
        SpriteStrip *s;

        if (has_layout) {
            strip = actors[i].strip;
            s = &g_chars[strip];
            actor_scale = scale;
            x = dst.x + (actors[i].x - s->frame_w / 2) * scale;
            /* Match the player's bottom-anchored sprite placement. */
            y = dst.y + (actors[i].y - PLAYER_H / 2 + PLAYER_H -
                         s->frame_h) * scale;
        } else {
            static const int fallback_x[VIKING_COUNT] = {320, 520, 720};
            strip = strip_by_name(i == 0 ? "erik" :
                                  (i == 1 ? "baelog" : "olaf"));
            s = (strip >= 0 && strip < g_char_count) ? &g_chars[strip] : NULL;
            actor_scale = 2;
            x = fallback_x[i];
            y = viking_y;
        }

        if (strip < 0 || !s)
            continue;

        actor_elapsed = elapsed_ms > (Uint32)(i * SPLASH_DROP_STAGGER_MS)
                            ? elapsed_ms - (Uint32)(i * SPLASH_DROP_STAGGER_MS)
                            : 0;
        drop_offset = splash_drop_offset(actor_elapsed, actor_scale);
        bounce = splash_landing_bounce(actor_elapsed, actor_scale);
        frame = actor_elapsed < SPLASH_DROP_DURATION_MS
                    ? splash_frame_index(s->frame_count, actor_elapsed, i * 2)
                    : 0;

        draw_splash_viking(renderer, strip, x, y - drop_offset - bounce,
                           actor_scale, frame);
    }
}

/* tela 0: créditos curtos com o trio original; Fang/Scorch pertencem à tela de título. */
static void draw_copyright(SDL_Renderer *renderer)
{
    static const char *lines[] = {
        "THE LOST VIKINGS II", "COPYRIGHT 1995", "INTERPLAY PRODUCTIONS",
        "BLIZZARD ENTERTAINMENT", "", "DEVELOPED BY", "BLIZZARD ENTERTAINMENT",
        "", "PRODUCED AND DISTRIBUTED BY", "INTERPLAY PRODUCTIONS", "",
        "LICENSED BY NINTENDO",
    };
    Uint32 elapsed_ms = SDL_GetTicks() - g_state_start;
    int i;
    int count = (int)(sizeof(lines) / sizeof(lines[0]));

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    for (i = 0; i < count; i++)
        if (lines[i][0])
            draw_text_centered(renderer, 64 + i * 30, 2, lines[i]);

    draw_splash_viking(renderer, strip_by_name("erik"),
                       320, 560, 2,
                       splash_frame_index(92, elapsed_ms, 0));
    draw_splash_viking(renderer, strip_by_name("baelog"),
                       608, 560, 2,
                       splash_frame_index(87, elapsed_ms, 2));
    draw_splash_viking(renderer, strip_by_name("olaf"),
                       896, 560, 2,
                       splash_frame_index(90, elapsed_ms, 4));
}

static Uint32 title_clock(void)
{
    if (g_title_start == 0)
        g_title_start = SDL_GetTicks();
    return SDL_GetTicks() - g_title_start;
}

/* queda do logo (ease-in por gravidade) e tremor no impacto */
static void logo_motion(Uint32 t, int rest_y, int *logo_y, int *sx, int *sy)
{
    *logo_y = rest_y;
    *sx = *sy = 0;
    if (t < 400) {
        double p = t / 400.0;
        *logo_y = -128 + (int)((128 + rest_y) * p * p);
    } else if (t < 700) {
        int k = (int)(700 - t) / 6;
        *sx = ((t / 16) & 1) ? k : -k;
        *sy = ((t / 24) & 1) ? -k : k;
    }
}

static void draw_logo_tex(SDL_Renderer *renderer, int y, int sx, int sy)
{
    SDL_Rect r;

    if (!g_ui_logo.texture)
        return;
    r.w = g_ui_logo.w * 2;
    r.h = g_ui_logo.h * 2;
    r.x = (SCREEN_W - r.w) / 2 + sx;
    r.y = y + sy;
    SDL_RenderCopy(renderer, g_ui_logo.texture, NULL, &r);
}

static void draw_logo(SDL_Renderer *renderer, Uint32 t, int sx, int sy, int rest_y)
{
    int logo_y;
    int dx, dy;

    logo_motion(t, rest_y, &logo_y, &dx, &dy);
    draw_logo_tex(renderer, logo_y, sx + dx, sy + dy);
}

/* tela 1: vikings + logo + PRESS START */
static void draw_title(SDL_Renderer *renderer)
{
    Uint32 t = title_clock();
    SDL_Rect dst;

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (g_title_texture) {
        int scale = 2;
        int alpha = 255;
        if (g_fade_start) {
            Uint32 fade = SDL_GetTicks() - g_fade_start;
            alpha = fade >= 500 ? 0 : 255 - (int)(fade * 255 / 500);
        }
        SDL_SetTextureAlphaMod(g_title_texture, (Uint8)alpha);
        dst.w = g_title_info.width * scale;
        dst.h = g_title_info.height * scale;
        dst.x = (SCREEN_W - dst.w) / 2;
        dst.y = 10;
        SDL_RenderCopy(renderer, g_title_texture, NULL, &dst);
    }
    draw_logo(renderer, t, 0, 0, 500);
    if ((SDL_GetTicks() / 500) & 1)
        draw_text_centered(renderer, 650, 2, "PRESS START");
}

/* tela 2: menu principal */
static void draw_menu(SDL_Renderer *renderer)
{
    static const char *items[] = {"NEW GAME", "OPTIONS", "PASSWORD"};
    Uint32 t = SDL_GetTicks() - g_menu_start;
    int logo_y = 60;
    int i;

    if (t < 400) /* sobe do rodape (press start) para o topo */
        logo_y = 500 + (60 - 500) * (int)t / 400;
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    draw_logo_tex(renderer, logo_y, 0, 0);
    for (i = 0; i < 3; i++)
        draw_text_centered(renderer, 400 + i * 40, 2, items[i]);
    if (g_ui_cursor.texture) {
        int w = (int)strlen(items[g_menu]) * 8 * 2;
        SDL_Rect r = {(SCREEN_W - w) / 2 - 44, 400 + g_menu * 40 - 8,
                      g_ui_cursor.w * 2, g_ui_cursor.h * 2};
        SDL_RenderCopy(renderer, g_ui_cursor.texture, NULL, &r);
    }
}

/* ------------------------------------------------------------------ movies */

static void movie_audio_start(const Uint8 *pcm, size_t len, int rate)
{
    SDL_AudioCVT cvt;
    int needed;

    /* SDL_AudioCVT stores source and converted lengths in signed ints. */
    if (!g_audio || !pcm || !len || len > (size_t)INT_MAX)
        return;
    needed = SDL_BuildAudioCVT(&cvt, AUDIO_U8, 1, rate, AUDIO_S16SYS, 1, g_audio_rate);
    if (needed < 0) {
        SDL_Log("audio do filme: %s", SDL_GetError());
        return;
    }
    /* A saida tambem precisa caber em int: ate len * len_mult bytes. */
    if (needed && (cvt.len_mult < 1 || len > (size_t)(INT_MAX / cvt.len_mult))) {
        SDL_Log("audio do filme grande demais para converter");
        return;
    }
    cvt.len = (int)len;
    cvt.buf = SDL_malloc(len * (size_t)(needed ? cvt.len_mult : 1));
    if (!cvt.buf) {
        SDL_Log("sem memoria para o audio do filme");
        return;
    }
    memcpy(cvt.buf, pcm, len);
    if (needed && (SDL_ConvertAudio(&cvt) < 0 || cvt.len_cvt < 0)) {
        SDL_Log("SDL_ConvertAudio do filme: %s", SDL_GetError());
        SDL_free(cvt.buf);
        return;
    }
    SDL_LockAudioDevice(g_audio);
    SDL_free(g_movie.pcm);
    g_movie.pcm = cvt.buf;
    g_movie.len = needed ? (Uint32)cvt.len_cvt : (Uint32)len;
    g_movie_pos = 0;
    g_movie_active = 1;
    SDL_UnlockAudioDevice(g_audio);
}

static void movie_audio_stop(void)
{
    if (!g_audio)
        return;
    SDL_LockAudioDevice(g_audio);
    g_movie_active = 0;
    SDL_UnlockAudioDevice(g_audio);
    SDL_free(g_movie.pcm);
    g_movie.pcm = NULL;
    g_movie.len = 0;
}

/* toca um filme VBV1 (B/Start/Esc pulam) */
/* Calcula o enquadramento do filme: preenche a tela e corta o excesso no centro. */
static void movie_viewport(int w, int h, SDL_Rect *src, SDL_Rect *dst)
{
    int scale = SCREEN_W / w;

    if (SCREEN_H / h > scale)
        scale = SCREEN_H / h;
    if (scale < 1)
        scale = 1;
    src->w = SCREEN_W / scale;
    src->h = SCREEN_H / scale;
    if (src->w > w)
        src->w = w;
    if (src->h > h)
        src->h = h;
    src->x = (w - src->w) / 2;
    src->y = (h - src->h) / 2;
    dst->w = src->w * scale;
    dst->h = src->h * scale;
    dst->x = (SCREEN_W - dst->w) / 2;
    dst->y = (SCREEN_H - dst->h) / 2;
}

static void play_movie(SDL_Renderer *renderer, const char *path)
{
    VbMovie movie;
    SDL_Texture *texture;
    Uint32 *argb;
    SDL_Rect dst, src_rect;
    Uint32 start, elapsed = 0;
    int w, h, was_paused;

    SDL_Log("filme: %s", path);
    if (!vb_open(&movie, path)) {
        SDL_Log("falha ao abrir %s", path);
        return;
    }
    w = movie.width;
    h = movie.height;
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                SDL_TEXTUREACCESS_STREAMING, w, h);
    argb = SDL_malloc((size_t)w * h * 4);
    if (!texture || !argb) {
        SDL_free(argb);
        if (texture)
            SDL_DestroyTexture(texture);
        vb_close(&movie);
        return;
    }
    /* preenche a tela: escala pelo maior fator e corta o excesso no centro */
    movie_viewport(w, h, &src_rect, &dst);

    was_paused = g_music_paused;
    g_music_paused = 1;
    if (g_audio) { /* corta SFX pendentes para nao vazar sobre o filme */
        int v;
        SDL_LockAudioDevice(g_audio);
        for (v = 0; v < MAX_VOICES; v++)
            g_voices[v].active = 0;
        SDL_UnlockAudioDevice(g_audio);
    }
    movie_audio_start(movie.audio, movie.audio_size, movie.rate);

    start = SDL_GetTicks();
    elapsed = 0;
    for (;;) {
        SDL_Event ev;
        int skip = 0;
        Uint32 dur = vb_next_frame(&movie);

        if (dur == 0)
            break;
        vb_frame_argb(&movie, argb);
        SDL_UpdateTexture(texture, NULL, argb, w * 4);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, &src_rect, &dst);
        SDL_RenderPresent(renderer);
        elapsed += dur;
        while ((SDL_GetTicks() - start) < elapsed) {
            if (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) {
                    SDL_PushEvent(&ev); /* Leave application quit for the main loop. */
                    skip = 1;
                    break;
                }
                if ((ev.type == SDL_KEYDOWN &&
                     (ev.key.keysym.sym == SDLK_ESCAPE || ev.key.keysym.sym == SDLK_RETURN)) ||
                    (ev.type == SDL_JOYBUTTONDOWN && ev.jbutton.which == 0 &&
                     (ev.jbutton.button == 1 || ev.jbutton.button == 10))) {
                    skip = 1;
                    break;
                }
            }
            SDL_Delay(2);
        }
        if (skip)
            break;
    }
    movie_audio_stop();
    g_music_paused = was_paused;
    SDL_Log("filme: fim");
    SDL_free(argb);
    SDL_DestroyTexture(texture);
    vb_close(&movie);
}

/*
 * Play the optional Hybrid scene as independent SDL layers. If its assets are
 * not installed, report failure so the caller can fall back to the original
 * VBV1 movie without changing the established opening path.
 */
static int play_hybrid_layered_opening(SDL_Renderer *renderer,
                                       const char *movie_path)
{
    LvOpeningScene scene;
    VbMovie audio_movie;
    Uint32 start, duration = 0;
    Uint64 video_duration_ms = 0;
    Uint64 audio_duration_ms;
    Uint64 duration_sum;
    int audio_open, was_paused, i;

    if (!lv_opening_scene_load(&scene, renderer, g_root))
        return 0;

    SDL_memset(&audio_movie, 0, sizeof(audio_movie));
    audio_open = vb_open(&audio_movie, movie_path);
    if (!audio_open || !audio_movie.audio || !audio_movie.audio_size ||
        audio_movie.rate == 0 || audio_movie.audio_bits != 8 ||
        audio_movie.audio_size > (size_t)INT_MAX) {
        if (audio_open)
            vb_close(&audio_movie);
        lv_opening_scene_destroy(&scene);
        return 0;
    }

    /*
     * VBV1 duration is attached to blocks, not exclusively to video blocks.
     * Sum every duration field, matching the extractor's file-level timing.
     */
    for (i = 0; i < audio_movie.block_count; i++) {
        if (audio_movie.blocks[i].duration)
            video_duration_ms += audio_movie.blocks[i].duration;
    }

    /*
     * The shipped DOS VBV1 soundtrack is 8-bit mono PCM. Its byte count and
     * sample rate provide a second duration source if some video blocks omit
     * duration metadata. Use the longer clock so neither picture nor audio is
     * cut off early when the two metadata sources differ slightly.
     */
    audio_duration_ms =
        ((Uint64)audio_movie.audio_size * 1000u) / audio_movie.rate;
    duration_sum = video_duration_ms > audio_duration_ms
                       ? video_duration_ms
                       : audio_duration_ms;

    if (video_duration_ms && audio_duration_ms &&
        (video_duration_ms > audio_duration_ms
             ? video_duration_ms - audio_duration_ms
             : audio_duration_ms - video_duration_ms) > 250u) {
        SDL_Log("Hybrid opening: duracao VBV1 diverge (video=%llu ms, audio=%llu ms)",
                (unsigned long long)video_duration_ms,
                (unsigned long long)audio_duration_ms);
    }

    if (duration_sum == 0)
        duration_sum = 12000;
    if (duration_sum > 60000) {
        SDL_Log("Hybrid opening: duracao limitada a 60000 ms");
        duration_sum = 60000;
    }
    duration = (Uint32)duration_sum;

    was_paused = g_music_paused;
    g_music_paused = 1;
    if (g_audio) {
        SDL_LockAudioDevice(g_audio);
        for (i = 0; i < MAX_VOICES; i++)
            g_voices[i].active = 0;
        SDL_UnlockAudioDevice(g_audio);
    }
    movie_audio_start(audio_movie.audio, audio_movie.audio_size,
                      audio_movie.rate);

    SDL_Log("Hybrid opening: cena em camadas iniciada (%u ms)", duration);
    start = SDL_GetTicks();
    while ((Uint32)(SDL_GetTicks() - start) < duration) {
        Uint32 frame_start = SDL_GetTicks();
        SDL_Event ev;
        int skip = 0;

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                SDL_PushEvent(&ev);
                skip = 1;
                break;
            }
            if (ev.type == SDL_KEYDOWN &&
                (ev.key.keysym.sym == SDLK_ESCAPE ||
                 ev.key.keysym.sym == SDLK_RETURN ||
                 ev.key.keysym.sym == SDLK_SPACE)) {
                skip = 1;
                break;
            }
            if (ev.type == SDL_JOYBUTTONDOWN && ev.jbutton.which == 0 &&
                (ev.jbutton.button == 1 || ev.jbutton.button == 10)) {
                skip = 1;
                break;
            }
        }
        if (skip)
            break;

        lv_opening_scene_render(renderer, &scene, SDL_GetTicks() - start);
        SDL_RenderPresent(renderer);
        /*
         * The main renderer is created with PRESENTVSYNC. Delay only for the
         * remaining frame budget when VSync did not already consume it.
         */
        {
            Uint32 frame_ms = SDL_GetTicks() - frame_start;
            if (frame_ms < 16)
                SDL_Delay(16 - frame_ms);
        }
    }

    movie_audio_stop();
    g_music_paused = was_paused;
    vb_close(&audio_movie);
    lv_opening_scene_destroy(&scene);
    SDL_Log("Hybrid opening: cena em camadas encerrada");
    return 1;
}

/* ------------------------------------------------------------------- overlay */

enum { OVL_NONE, OVL_RESUME, OVL_MUSIC, OVL_PREV, OVL_NEXT, OVL_PAUSEOPT, OVL_BAR, OVL_PROFILE, OVL_DOS_VISUALS, OVL_SCALE, OVL_DEFAULTS, OVL_QUIT };

static int g_pause_on_menu = 1;

#define VIDEO_CONFIG_PATH ASSET_ROOT "/video.cfg"

static const char *presentation_profile_name(LvPresentationProfile profile)
{
    switch (profile) {
    case LV_PRESENTATION_SNES_ENHANCED: return "SNES ENHANCED";
    case LV_PRESENTATION_HYBRID_3D: return "HYBRID 3D PENDENTE";
    case LV_PRESENTATION_SNES_ORIGINAL:
    default: return "SNES ORIGINAL";
    }
}

static void presentation_load(void)
{
    FILE *file;
    int version, profile, aspect, scale, filter, dos;
    lv_presentation_config_defaults(&g_presentation);
    file = fopen(VIDEO_CONFIG_PATH, "r");
    if (!file)
        return;
    if (fscanf(file, "%d %d %d %d %d %d",
               &version, &profile, &aspect, &scale, &filter, &dos) == 6) {
        g_presentation.version = (unsigned int)version;
        g_presentation.profile = (LvPresentationProfile)profile;
        g_presentation.aspect = (LvAspectMode)aspect;
        g_presentation.scale = (LvScaleMode)scale;
        g_presentation.filter = (LvFilterMode)filter;
        g_presentation.dos_visuals_enabled = dos != 0;
        lv_presentation_config_sanitize(&g_presentation);
    }
    fclose(file);
}

static void presentation_save(void)
{
    FILE *file;
    if (g_presentation_no_persist)
        return;
    file = fopen(VIDEO_CONFIG_PATH, "w");
    if (!file)
        return;
    fprintf(file, "%u %d %d %d %d %d\n",
            g_presentation.version, (int)g_presentation.profile,
            (int)g_presentation.aspect, (int)g_presentation.scale,
            (int)g_presentation.filter,
            g_presentation.dos_visuals_enabled ? 1 : 0);
    fclose(file);
}

static void presentation_cycle_profile(void)
{
    g_presentation.profile = (LvPresentationProfile)(((int)g_presentation.profile + 1) % 3);
    if (g_presentation.profile != LV_PRESENTATION_HYBRID_3D)
        g_presentation.dos_visuals_enabled = false;
    presentation_save();
}

static void presentation_toggle_scale(void)
{
    g_presentation.scale = g_presentation.scale == LV_SCALE_INTEGER
                               ? LV_SCALE_FIT : LV_SCALE_INTEGER;
    presentation_save();
}

static void presentation_toggle_dos_visuals(void)
{
    if (lv_presentation_toggle_dos_visuals(&g_presentation))
        presentation_save();
}

static void presentation_reset(void)
{
    lv_presentation_config_defaults(&g_presentation);
    presentation_save();
}

static int overlay_key(int sym)
{
    static const int actions[] = {OVL_RESUME, OVL_MUSIC, OVL_PREV, OVL_NEXT, OVL_PAUSEOPT,
                                  OVL_BAR, OVL_PROFILE, OVL_DOS_VISUALS, OVL_SCALE,
                                  OVL_DEFAULTS, OVL_QUIT};

    if (sym == SDLK_UP) {
        g_overlay_sel = (g_overlay_sel + 10) % 11;
        return OVL_NONE;
    }
    if (sym == SDLK_DOWN) {
        g_overlay_sel = (g_overlay_sel + 1) % 11;
        return OVL_NONE;
    }
    if (sym == SDLK_ESCAPE || sym == SDLK_b)
        return OVL_RESUME;
    if (sym == SDLK_RETURN || sym == SDLK_SPACE || sym == SDLK_a)
        return actions[g_overlay_sel];
    return OVL_NONE;
}

static int overlay_sym_for_button(int b)
{
    if (b == 13 || b == 8) return SDLK_UP;   /* d-pad cima / ZL: item anterior */
    if (b == 15) return SDLK_DOWN;           /* d-pad baixo */
    if (b == 9) return SDLK_a;               /* ZR: OK */
    if (b == 0) return SDLK_a;
    if (b == 1) return SDLK_b;
    return 0;
}

static void overlay_apply(int act, int *done, int *reload, int *current)
{
    if (act == OVL_RESUME) {
        g_paused = 0;
    } else if (act == OVL_MUSIC) {
        g_music_paused = !g_music_paused;
    } else if (act == OVL_PREV && *current > 0) {
        (*current)--;
        *reload = 1;
        g_paused = 0;
    } else if (act == OVL_NEXT) {
        *current = next_level_index(*current);
        *reload = 1;
        g_paused = 0;
    } else if (act == OVL_PAUSEOPT) {
        g_pause_on_menu = !g_pause_on_menu;
    } else if (act == OVL_BAR) {
        g_bar_bottom = !g_bar_bottom;
    } else if (act == OVL_PROFILE) {
        presentation_cycle_profile();
    } else if (act == OVL_DOS_VISUALS) {
        presentation_toggle_dos_visuals();
    } else if (act == OVL_SCALE) {
        presentation_toggle_scale();
    } else if (act == OVL_DEFAULTS) {
        presentation_reset();
    } else if (act == OVL_QUIT) {
        *done = 1;
    }
}

/* Ordem intencional: navio primeiro, prisao depois; nao depende do manifesto. */
static void play_snes_intro(SDL_Renderer *renderer)
{
    static const char *sequence[] = {
        "cutscene_intro_viking_ship",
        "cutscene_intro_prison"
    };
    SDL_Texture *screens[2];
    LevelInfo infos[2];
    int count = 0, i;

    for (i = 0; i < 2; i++) {
        int index = find_level_index_by_name(g_levels, g_level_count, sequence[i]);
        if (index < 0) {
            SDL_Log("cutscene SNES ausente: %s", sequence[i]);
            continue;
        }
        memset(&infos[count], 0, sizeof(infos[count]));
        screens[count] = load_level(renderer, index, &infos[count]);
        if (!screens[count]) {
            SDL_free(infos[count].attrs);
            SDL_free(infos[count].objects);
            SDL_Log("falha ao carregar cutscene SNES: %s", sequence[i]);
            continue;
        }
        count++;
    }

    for (i = 0; i < count; i++) {
        Uint32 start = SDL_GetTicks();
        int advance = 0;
        while (!advance) {
            SDL_Event ev;
            draw_level_screen(renderer, screens[i], &infos[i], -1);
            SDL_RenderPresent(renderer);
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) {
                    SDL_PushEvent(&ev);
                    advance = 1;
                    break; /* Do not re-poll the event we just re-queued. */
                } else if (ev.type == SDL_KEYDOWN &&
                           (ev.key.keysym.sym == SDLK_SPACE ||
                            ev.key.keysym.sym == SDLK_RETURN ||
                            ev.key.keysym.sym == SDLK_a)) {
                    advance = 1;
                } else if (ev.type == SDL_JOYBUTTONDOWN &&
                           (ev.jbutton.button == 0 || ev.jbutton.button == 10)) {
                    advance = 1;
                }
            }
            /* 5 s e fallback de prototipo, nao duracao SNES validada. */
            if (SDL_GetTicks() - start > 5000)
                advance = 1;
            SDL_Delay(16);
        }
        SDL_DestroyTexture(screens[i]);
        SDL_free(infos[i].attrs);
        SDL_free(infos[i].objects);
    }
}

static void draw_inventory(SDL_Renderer *renderer)
{
    static const char *names[] = {"ERIK", "BALEOG", "OLAF"};
    SDL_Rect panel = {SCREEN_W / 2 - 320, 90, 640, 480};
    HudPart *ports = hud_part("hud_portraits");
    int i, s;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 210);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 220, 220, 220, 255);
    SDL_RenderDrawRect(renderer, &panel);
    draw_text_centered(renderer, panel.y + 16, 2, "INVENTARIO");
    for (i = 0; i < 3; i++) {
        int cx = panel.x + 40 + i * 200;
        draw_text(renderer, cx, panel.y + 70, 2, names[i]);
        if (ports && ports->frame_h > 0) {
            int state = g_vikings[i].hp <= 0 ? 2 : (i == g_active ? 0 : 1);
            int frame = hud_portrait_frame(i, state);
            SDL_Rect src = {0, frame * ports->frame_h, HUD_PORTRAIT_W, HUD_PORTRAIT_H};
            SDL_Rect dst = {cx, panel.y + 100, HUD_PORTRAIT_W * 2, HUD_PORTRAIT_H * 2};
            if ((frame + 1) * ports->frame_h <= ports->h)
                SDL_RenderCopy(renderer, ports->texture, &src, &dst);
        }
        for (s = 0; s < 4; s++) { /* grade 2x2 */
            SDL_Rect slot = {cx + 80 + (s % 2) * 52, panel.y + 100 + (s / 2) * 52, 48, 48};
            SDL_SetRenderDrawColor(renderer, 90, 90, 90, 255);
            SDL_RenderDrawRect(renderer, &slot);
            if (i == g_active && s == g_inv_sel[i]) {
                SDL_SetRenderDrawColor(renderer, 255, 220, 60, 255);
                SDL_RenderDrawRect(renderer, &slot);
            }
            if (s < g_inv_count[i]) {
                int kind = g_inv_kinds[i][s];
                EntitySprite *es = (kind >= 0 && kind < 256) ? &g_entity_sprites[kind] : NULL;
                if (es && es->texture) {
                    SDL_Rect fit = slot;
                    if (es->w * 2 <= slot.w && es->h * 2 <= slot.h) {
                        fit.w = es->w * 2;
                        fit.h = es->h * 2;
                        fit.x = slot.x + (slot.w - fit.w) / 2;
                        fit.y = slot.y + (slot.h - fit.h) / 2;
                    }
                    SDL_RenderCopy(renderer, es->texture, NULL, &fit);
                }
            }
        }
    }
    draw_text_centered(renderer, panel.y + panel.h - 36, 2, "A/X USA  B FECHA");
}

#define BAR_H (HUD_NATIVE_H * HUD_SCALE)

/* Guarda o item coletado no inventario do viking ativo (max. 4 slots). */
static void inventory_add(int kind)
{
    int slot = g_inv_count[g_active];

    if (slot < 4) {
        g_inv_kinds[g_active][slot] = kind;
        g_inv_count[g_active]++;
    }
    g_key_count++;
}

/* Move a selecao 2x2 do inventario do viking ativo. */
static void inventory_move(int dx, int dy)
{
    int v = g_active;
    int col = g_inv_sel[v] & 1;
    int row = g_inv_sel[v] >> 1;

    col = (col + dx + 2) & 1;
    row = (row + dy + 2) & 1;
    g_inv_sel[v] = row * 2 + col;
}

/* Usa o item selecionado. PROTOTIPO: os efeitos dos itens ainda nao foram
 * mapeados no material extraido; por ora o item e consumido e o slot e
 * compactado. Chaves ficam em g_key_count e nao passam por aqui. */
static int inventory_use(void)
{
    int v = g_active;
    int slot = g_inv_sel[v];
    int i;

    if (slot < 0 || slot >= g_inv_count[v])
        return 0;
    if (g_sfx_pickup >= 0)
        play_sfx(g_sfx_pickup);
    for (i = slot; i + 1 < g_inv_count[v]; i++)
        g_inv_kinds[v][i] = g_inv_kinds[v][i + 1];
    g_inv_count[v]--;
    if (g_inv_sel[v] >= g_inv_count[v])
        g_inv_sel[v] = g_inv_count[v] ? g_inv_count[v] - 1 : 0;
    return 1;
}

/* Desenha o HUD com a arte original (borda, retratos e folha de itens),
 * no topo ou embaixo conforme g_bar_bottom. */
static void draw_hud(SDL_Renderer *renderer)
{
    HudPart *border = hud_part("hud_border");
    HudPart *ports = hud_part("hud_portraits");
    HudPart *items = hud_part("hud_items");
    HudPart *cursor = hud_part("hud_cursor");
    int y0 = hud_bar_y();
    int x0 = hud_x0();
    int i, j;

    if (border) {
        SDL_Rect dst = {x0, y0, HUD_NATIVE_W * HUD_SCALE, HUD_NATIVE_H * HUD_SCALE};
        SDL_RenderCopy(renderer, border->texture, NULL, &dst);
    }
    if (ports && ports->frame_h > 0) {
        for (i = 0; i < VIKING_COUNT; i++) {
            int state = g_vikings[i].hp <= 0 ? 2 : (i == g_active ? 0 : 1);
            int frame = hud_portrait_frame(i, state);
            SDL_Rect src = {0, frame * ports->frame_h, HUD_PORTRAIT_W, HUD_PORTRAIT_H};
            SDL_Rect dst = {x0 + (HUD_PORTRAIT_X + HUD_BOX_STRIDE * i) * HUD_SCALE,
                            y0 + HUD_PORTRAIT_Y * HUD_SCALE,
                            HUD_PORTRAIT_W * HUD_SCALE, HUD_PORTRAIT_H * HUD_SCALE};
            if ((frame + 1) * ports->frame_h <= ports->h)
                SDL_RenderCopy(renderer, ports->texture, &src, &dst);
        }
    }
    for (i = 0; i < VIKING_COUNT; i++) {
        for (j = 0; j < 4; j++) {
            int nx, ny;
            SDL_Rect dst, src;
            hud_slot_pos(i, j, &nx, &ny);
            dst.x = x0 + nx * HUD_SCALE;
            dst.y = y0 + ny * HUD_SCALE;
            dst.w = dst.h = HUD_ITEM_SIZE * HUD_SCALE;
            if (items) {
                hud_icon_src(1, &src); /* 0 = lixeira, 1 = slot vazio */
                SDL_RenderCopy(renderer, items->texture, &src, &dst);
            }
            if (j < g_inv_count[i]) {
                int kind = g_inv_kinds[i][j];
                EntitySprite *es = (kind >= 0 && kind < 256) ? &g_entity_sprites[kind] : NULL;
                if (es && es->texture) {
                    int s = HUD_SCALE;
                    SDL_Rect fit;
                    while (s > 1 && (es->w * s > dst.w || es->h * s > dst.h))
                        s--;
                    fit.w = es->w * s;
                    fit.h = es->h * s;
                    fit.x = dst.x + (dst.w - fit.w) / 2;
                    fit.y = dst.y + (dst.h - fit.h) / 2;
                    SDL_RenderCopy(renderer, es->texture, NULL, &fit);
                }
            }
            if (cursor && i == g_active && j == g_inv_sel[i]) {
                SDL_Rect cdst = {dst.x, dst.y, dst.w, dst.h / 2};
                SDL_RenderCopy(renderer, cursor->texture, NULL, &cdst);
            }
        }
    }
    if (items) {
        SDL_Rect src, dst = {x0 + HUD_TRASH_X * HUD_SCALE, y0 + HUD_PORTRAIT_Y * HUD_SCALE,
                             HUD_ITEM_SIZE * HUD_SCALE, HUD_ITEM_SIZE * HUD_SCALE};
        hud_icon_src(0, &src);
        SDL_RenderCopy(renderer, items->texture, &src, &dst);
    }
    /* HP: tres pontos vermelhos sob cada retrato, na posicao medida no frame
     * SNES. PROTOTIPO: o asset hud_hpbar ainda nao foi decodificado. */
    SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
    for (i = 0; i < VIKING_COUNT; i++) {
        for (j = 0; j < g_vikings[i].hp && j < 3; j++) {
            SDL_Rect dot = {x0 + (HUD_PORTRAIT_X + 1 + j * 8 + HUD_BOX_STRIDE * i) * HUD_SCALE,
                            y0 + 42 * HUD_SCALE, 4 * HUD_SCALE, 5 * HUD_SCALE};
            SDL_RenderFillRect(renderer, &dot);
        }
    }
}

static void draw_overlay(SDL_Renderer *renderer)
{
    static const char *items[] = {"CONTINUAR", "MUSICA", "NIVEL ANTERIOR", "NIVEL PROXIMO",
                                  "PAUSA NO MENU", "BARRA EMBAIXO", "PERFIL DE VIDEO",
                                  "ABERTURA DOS", "ESCALA DE VIDEO", "RESTAURAR VIDEO", "SAIR"};
    SDL_Rect panel = {SCREEN_W / 2 - 300, 54, 600, 612};
    int i;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 210);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 220, 220, 220, 255);
    SDL_RenderDrawRect(renderer, &panel);
    draw_text_centered(renderer, panel.y + 16, 2, "PAUSA");
    for (i = 0; i < 11; i++) {
        const char *label = items[i];
        int y = panel.y + 54 + i * 48;
        int w;
        SDL_Rect r;
        if (i == 1)
            label = g_music_paused ? "MUSICA OFF" : "MUSICA ON";
        else if (i == 4)
            label = g_pause_on_menu ? "PAUSA NO MENU ON" : "PAUSA NO MENU OFF";
        else if (i == 5)
            label = g_bar_bottom ? "BARRA EMBAIXO ON" : "BARRA EMBAIXO OFF";
        else if (i == 6)
            label = presentation_profile_name(g_presentation.profile);
        else if (i == 7)
            label = g_presentation.profile == LV_PRESENTATION_HYBRID_3D
                        ? (g_presentation.dos_visuals_enabled ? "ABERTURA DOS ON - REINICIE"
                                                             : "ABERTURA DOS OFF - REINICIE")
                        : "ABERTURA DOS SO NO HYBRID";
        else if (i == 8)
            label = g_presentation.scale == LV_SCALE_INTEGER ? "ESCALA INTEIRA" : "AJUSTAR A TELA";
        else if (i == 9)
            label = "RESTAURAR VIDEO";
        draw_text_centered(renderer, y, 2, label);
        if (i == g_overlay_sel) {
            w = (int)strlen(label) * 8 * 2;
            r.x = (SCREEN_W - w) / 2 - 36;
            r.y = y - 4;
            r.w = 20;
            r.h = 20;
            SDL_SetRenderDrawColor(renderer, 255, 220, 60, 255);
            SDL_RenderFillRect(renderer, &r);
        }
    }
}

/* ------------------------------------------------------------ self-test */

#define ST_CHECK(cond, label) do { \
    checks++; \
    if (cond) { \
        if (out) fprintf(out, "PASS %s\n", label); \
    } else { \
        fails++; \
        if (out) fprintf(out, "FAIL %s\n", label); \
    } \
} while (0)

/* Roda com o arquivo-sinal no SD: valida decodificador VB, textos, colisao e
 * montagem de entidades, grava selftest.log e encerra sem abrir janela. */
static int run_self_test(void)
{
    FILE *out = fopen(ASSET_ROOT "/selftest.log", "w");
    int checks = 0, fails = 0;

    snprintf(g_root, sizeof(g_root), "%s", ASSET_ROOT);
    load_texts();

    /* VBV1: hashes de referencia (validados contra a implementacao Python) */
    {
        VbMovie m;
        if (vb_open(&m, ASSET_ROOT "/assets/fmv/intro.vb")) {
            static const Uint32 want[] = {
                0x12eb0089u, 0xff33b288u, 0x575ae47bu, 0x44cd6676u,
                0xf914d21du, 0x72dc92dau, 0x860e6e2cu, 0x24bf1c87u,
                0x55f374a1u, 0xba22d6f5u, 0xaf5bd73fu, 0xad18d1fcu,
                0xd8c30ff2u,
            };
            int frames = 0, total = 0, wi = 0;
            for (;;) {
                int dur = vb_next_frame(&m);
                char label[64];
                if (!dur)
                    break;
                if (frames % 100 == 0 && wi < (int)(sizeof(want) / sizeof(want[0]))) {
                    Uint32 hash = 2166136261u;
                    int i;
                    for (i = 0; i < m.width * m.height; i++) {
                        hash ^= m.frame[i];
                        hash *= 16777619u;
                    }
                    snprintf(label, sizeof(label), "vb hash quadro %d", frames);
                    ST_CHECK(hash == want[wi], label);
                    wi++;
                }
                frames++;
                total += dur;
            }
            ST_CHECK(frames == 1205, "vb total de quadros");
            ST_CHECK(total == 100416, "vb duracao total");
            ST_CHECK(fabs(m.audio_size / (double)m.rate - total / 1000.0) < 1.0,
                     "vb audio acompanha o video");
            vb_close(&m);
        } else {
            ST_CHECK(0, "vb abre intro.vb");
        }
    }

    /* textos dos objetos */
    {
        LevelObject o;
        memset(&o, 0, sizeof(o));
        o.kind = 29;
        o.param2 = 123;
        ST_CHECK(object_text_id(&o) == 123, "texto kind 29 = param2");
        o.kind = 31;
        o.param2 = 0x0106;
        ST_CHECK(object_text_id(&o) == 6, "texto kind 31 = byte baixo");
        o.kind = 21;
        ST_CHECK(object_text_id(&o) == -1, "kind 21 sem texto");
        o.kind = 30;
        o.param1 = 2087;
        ST_CHECK(object_text_id(&o) == -1, "spawn sem texto");
    }

    /* colisao */
    {
        LevelInfo lv;
        Uint16 attrs[16];
        memset(&lv, 0, sizeof(lv));
        memset(attrs, 0, sizeof(attrs));
        lv.tile_px = 16;
        lv.map_w = 4;
        lv.map_h = 4;
        lv.attrs = attrs;
        attrs[1 * 4 + 1] = 0x01; /* chao plano no tile (1,1) */
        ST_CHECK(highest_surface(&lv, 16, 0, 31) == 16, "colisao chao plano");
        ST_CHECK(highest_surface(&lv, 16, 0, 15) == 0x7FFFFFFF, "colisao vazio");
        attrs[2 * 4 + 2] = 0x30; /* rampa 45 graus */
        ST_CHECK(highest_surface(&lv, 32, 32, 47) == 32 + 1,
                 "colisao rampa x0");
        ST_CHECK(highest_surface(&lv, 47, 32, 47) == 32 + 16,
                 "colisao rampa x15");
    }

    /* montagem de entidades */
    {
        LevelInfo lv;
        LevelObject objs[3];
        memset(&lv, 0, sizeof(lv));
        memset(objs, 0, sizeof(objs));
        lv.objects = objs;
        lv.object_count = 3;
        objs[0].kind = 31;
        objs[0].param2 = 6;
        objs[1].kind = 29;
        objs[1].param2 = 8;
        objs[2].kind = 21;
        entities_from_level(&lv);
        ST_CHECK(g_entity_count == 3, "entidades montadas");
        ST_CHECK(g_entities[0].text_pos == text_pos_by_index(6), "entidade 0 texto");
        ST_CHECK(g_entities[2].text_pos == -1, "entidade 2 sem texto");
        SDL_free(g_entities);
        g_entities = NULL;
        g_entity_count = 0;
    }

    /* navegacao do overlay */
    {
        int saved = g_overlay_sel;
        g_overlay_sel = 0;
        ST_CHECK(overlay_key(SDLK_UP) == OVL_NONE && g_overlay_sel == 10, "overlay sobe (wrap)");
        ST_CHECK(overlay_key(SDLK_DOWN) == OVL_NONE && g_overlay_sel == 0, "overlay desce (wrap)");
        ST_CHECK(overlay_key(SDLK_b) == OVL_RESUME, "overlay B fecha");
        g_overlay_sel = 0;
        ST_CHECK(overlay_key(SDLK_a) == OVL_RESUME, "overlay A no item 0 continua");
        g_overlay_sel = saved;
    }

    /* enquadramento do filme */
    {
        SDL_Rect s, d;
        movie_viewport(320, 240, &s, &d);
        ST_CHECK(s.x == 0 && s.y == 30 && s.w == 320 && s.h == 180,
                 "viewport 320x240 corta 30 linhas");
        ST_CHECK(d.x == 0 && d.y == 0 && d.w == SCREEN_W && d.h == SCREEN_H,
                 "viewport 320x240 preenche a tela");
        movie_viewport(640, 480, &s, &d);
        ST_CHECK(s.x == 0 && s.y == 60 && s.w == 640 && s.h == 360,
                 "viewport 640x480 corta 60 linhas");
        movie_viewport(SCREEN_W, SCREEN_H, &s, &d);
        ST_CHECK(s.x == 0 && s.y == 0 && s.w == SCREEN_W && s.h == SCREEN_H,
                 "viewport nativo sem corte");
    }

    /* progressao e acoes do overlay */
    {
        int saved_count = g_level_count;
        LevelEntry saved[3];

        memcpy(saved, g_levels, sizeof(saved));
        g_level_count = 3;
        memset(g_levels, 0, sizeof(saved));
        g_levels[0].id = 10;
        g_levels[0].next = 30;
        g_levels[1].id = 20;
        g_levels[1].next = -1;
        g_levels[2].id = 30;
        g_levels[2].next = 20;
        ST_CHECK(next_level_index(0) == 2, "progressao segue next_level");
        ST_CHECK(next_level_index(2) == 1, "progressao volta pelo next");
        g_levels[1].next = 99;
        ST_CHECK(next_level_index(1) == 2, "progressao cai no proximo do diretorio");
        memcpy(g_levels, saved, sizeof(saved));
        g_level_count = saved_count;
    }
    {
        int done = 0, reload = 0, cur = 0;
        int saved_pause = g_pause_on_menu, saved_paused = g_paused, saved_music = g_music_paused;
        int saved_sel = g_overlay_sel;

        g_overlay_sel = 7;
        ST_CHECK(overlay_key(SDLK_a) == OVL_DOS_VISUALS,
                 "overlay seleciona opcao ABERTURA DOS");
        g_overlay_sel = 8;
        ST_CHECK(overlay_key(SDLK_a) == OVL_SCALE,
                 "overlay mantem ESCALA apos ABERTURA DOS");
        g_overlay_sel = 9;
        ST_CHECK(overlay_key(SDLK_a) == OVL_DEFAULTS,
                 "overlay mantem RESTAURAR VIDEO apos ESCALA");
        g_overlay_sel = 10;
        ST_CHECK(overlay_key(SDLK_a) == OVL_QUIT,
                 "overlay mantem SAIR no ultimo item");
        g_overlay_sel = saved_sel;

        g_paused = 1;
        overlay_apply(OVL_RESUME, &done, &reload, &cur);
        ST_CHECK(g_paused == 0, "overlay CONTINUAR despausa");
        overlay_apply(OVL_PAUSEOPT, &done, &reload, &cur);
        ST_CHECK(g_pause_on_menu != saved_pause, "overlay alterna PAUSA NO MENU");
        overlay_apply(OVL_MUSIC, &done, &reload, &cur);
        ST_CHECK(g_music_paused != saved_music, "overlay alterna MUSICA");
        {
            LvPresentationConfig saved_presentation = g_presentation;
            int saved_no_persist = g_presentation_no_persist;
            g_presentation_no_persist = 1;
            presentation_cycle_profile();
            ST_CHECK(g_presentation.profile != saved_presentation.profile,
                     "overlay troca perfil de video");
            presentation_toggle_scale();
            ST_CHECK(g_presentation.scale != saved_presentation.scale,
                     "overlay troca escala de video");
            presentation_reset();
            ST_CHECK(g_presentation.profile == LV_PRESENTATION_SNES_ORIGINAL &&
                     g_presentation.scale == LV_SCALE_INTEGER,
                     "overlay restaura video SNES Original");
            g_presentation = saved_presentation;
            g_presentation_no_persist = saved_no_persist;
        }
        ST_CHECK(done == 0, "overlay nao sai do jogo");
        g_pause_on_menu = saved_pause;
        g_paused = saved_paused;
        g_music_paused = saved_music;
    }

    /* lookup de cutscenes independe da ordem do manifesto */
    {
        LevelEntry fixture[2];
        memset(fixture, 0, sizeof(fixture));
        snprintf(fixture[0].short_name, sizeof(fixture[0].short_name), "%s", "cutscene_intro_prison");
        snprintf(fixture[1].short_name, sizeof(fixture[1].short_name), "%s", "cutscene_intro_viking_ship");
        ST_CHECK(find_level_index_by_name(fixture, 2, "cutscene_intro_viking_ship") == 1,
                 "ordem SNES localiza navio pelo nome");
        ST_CHECK(find_level_index_by_name(fixture, 2, "cutscene_intro_prison") == 0,
                 "ordem SNES localiza prisao pelo nome");
        ST_CHECK(find_level_index_by_name(fixture, 2, "missing") == -1,
                 "cutscene ausente retorna indice invalido");
    }

    /* abertura so usa DOS quando o jogador habilita Hybrid explicitamente */
    {
        LvPresentationConfig saved = g_presentation;
        int movie, snes;

        g_presentation.profile = LV_PRESENTATION_SNES_ORIGINAL;
        g_presentation.dos_visuals_enabled = false;
        movie = snes = 0;
        request_opening(&movie, &snes);
        ST_CHECK(snes == 1 && movie == 0, "abertura SNES no perfil original");

        /* Enhanced nunca troca a identidade dos assets, mesmo com flag obsoleta. */
        g_presentation.profile = LV_PRESENTATION_SNES_ENHANCED;
        g_presentation.dos_visuals_enabled = true;
        movie = snes = 0;
        request_opening(&movie, &snes);
        ST_CHECK(snes == 1 && movie == 0, "abertura SNES no perfil enhanced");

        g_presentation.profile = LV_PRESENTATION_HYBRID_3D;
        g_presentation.dos_visuals_enabled = false;
        movie = snes = 0;
        request_opening(&movie, &snes);
        ST_CHECK(snes == 1 && movie == 0, "Hybrid sem opt-in preserva abertura SNES");

        g_presentation.dos_visuals_enabled = true;
        movie = snes = 0;
        request_opening(&movie, &snes);
        ST_CHECK(movie == 1 && snes == 0, "Hybrid com opt-in pode usar FMV DOS");

        snes = 1;
        request_opening(NULL, &snes);
        ST_CHECK(snes == 0, "abertura aceita saida movie nula");
        movie = 0;
        request_opening(&movie, NULL);
        ST_CHECK(movie == 1, "abertura aceita saida SNES nula");
        g_presentation = saved;
    }

    /* inventario */
    {
        int saved_active = g_active, saved_keys = g_key_count;
        int saved_count[VIKING_COUNT];
        int saved_kinds[VIKING_COUNT][4];

        memcpy(saved_count, g_inv_count, sizeof(saved_count));
        memcpy(saved_kinds, g_inv_kinds, sizeof(saved_kinds));
        memset(g_inv_count, 0, sizeof(g_inv_count));
        g_key_count = 0;
        g_active = 1;
        inventory_add(10);
        inventory_add(11);
        ST_CHECK(g_inv_count[1] == 2 && g_key_count == 2, "inventario guarda itens");
        ST_CHECK(g_inv_kinds[1][0] == 10 && g_inv_kinds[1][1] == 11, "inventario preserva ordem");
        inventory_add(12);
        inventory_add(13);
        inventory_add(14); /* excede 4 slots */
        ST_CHECK(g_inv_count[1] == 4, "inventario limita a 4 slots");
        ST_CHECK(g_key_count == 5, "contador de chaves nao e limitado");
        memcpy(g_inv_count, saved_count, sizeof(saved_count));
        memcpy(g_inv_kinds, saved_kinds, sizeof(saved_kinds));
        g_key_count = saved_keys;
        g_active = saved_active;
    }

    /* layout do HUD (arte original) */
    {
        int x, y, saved = g_bar_bottom;

        ST_CHECK(hud_portrait_frame(0, 0) == 0 && hud_portrait_frame(2, 0) == 2,
                 "hud retrato ativo por viking");
        ST_CHECK(hud_portrait_frame(1, 1) == 6 && hud_portrait_frame(2, 2) == 12,
                 "hud retrato inativo/morto");
        hud_slot_pos(0, 0, &x, &y);
        ST_CHECK(x == 48 && y == 16, "hud slot 0 do Erik");
        hud_slot_pos(2, 3, &x, &y);
        ST_CHECK(x == 208 && y == 32, "hud slot 3 do Olaf");
        g_bar_bottom = 0;
        ST_CHECK(hud_bar_y() == 0, "hud no topo");
        g_bar_bottom = 1;
        ST_CHECK(hud_bar_y() == SCREEN_H - HUD_NATIVE_H * HUD_SCALE, "hud embaixo");
        ST_CHECK(hud_x0() == 128, "hud centralizado");
        g_bar_bottom = saved;
    }

    /* habilidades por viking (textos do jogo 009..035) */
    {
        AbilityState e, b, o;
        int i;

        ability_reset(&e, VIKING_ERIK);
        ability_reset(&b, VIKING_BAELOG);
        ability_reset(&o, VIKING_OLAF);
        ST_CHECK(viking_action(VIKING_ERIK) == ACT_JUMP &&
                 viking_action(VIKING_BAELOG) == ACT_SWORD &&
                 viking_action(VIKING_OLAF) == ACT_SHIELD, "acao B por viking");
        ST_CHECK(ability_jump(&e, 1) == viking_stats(VIKING_ERIK)->jump_power, "erik pula");
        ST_CHECK(ability_jump(&b, 1) == 0 && ability_jump(&o, 1) == 0,
                 "baelog/olaf nao pulam");
        ST_CHECK(ability_jump(&e, 0) > 0 && e.turbo > 0, "erik turbo-pulo no ar");
        ST_CHECK(ability_jump(&e, 0) == 0, "turbo-pulo so uma vez por ar");

        ability_reset(&e, VIKING_ERIK);
        ST_CHECK(ability_speed(&e) == viking_stats(VIKING_ERIK)->speed, "velocidade base");
        ability_special(&e, 1, 0);
        ST_CHECK(ability_speed(&e) == viking_stats(VIKING_ERIK)->turbo_speed,
                 "Y do erik liga o turbo");
        for (i = 0; i < 25; i++)
            ability_tick(&e);
        ST_CHECK(ability_speed(&e) == viking_stats(VIKING_ERIK)->speed, "turbo expira");

        ability_reset(&b, VIKING_BAELOG);
        ST_CHECK(ability_attack_range(&b) == viking_stats(VIKING_BAELOG)->sword_range,
                 "espada tem alcance curto");
        ability_special(&b, 1, 0);
        ST_CHECK(b.arm == 1 &&
                 ability_attack_range(&b) == viking_stats(VIKING_BAELOG)->arm_range,
                 "braco bionico tem alcance longo");
        ability_tick(&b);
        ST_CHECK(b.arm == 0, "braco bionico e um golpe");

        ability_reset(&o, VIKING_OLAF);
        ST_CHECK(!ability_blocks(&o), "olaf sem escudo nao bloqueia");
        ability_hold(&o, 1, 0);
        ST_CHECK(ability_blocks(&o), "olaf com escudo bloqueia");
        ST_CHECK(ability_glide(&o, 8) == 2, "escudo planeia na queda");
        ST_CHECK(ability_hitbox_h(&o) == 20, "hitbox normal");
        ability_hold(&o, 1, 1);
        ST_CHECK(ability_hitbox_h(&o) == 10, "escudo encolhe para baixo");
        ST_CHECK(ability_special(&o, 1, 1) == 0, "gas nao funciona no chao");
        ST_CHECK(ability_special(&o, 0, 0) == 0, "gas nao funciona subindo");
        ST_CHECK(ability_special(&o, 0, 1) == viking_stats(VIKING_OLAF)->gas_boost,
                 "gas impulsiona caindo");
        ST_CHECK(ability_special(&o, 0, 1) == 0, "gas e um impulso por queda");
        ability_grounded(&o);
        ST_CHECK(ability_special(&o, 0, 1) > 0, "gas recarrega no chao");
    }

    /* selecao e uso do inventario 2x2 */
    {
        int saved_active = g_active, saved_sel = g_inv_sel[0];
        int saved_count[VIKING_COUNT];
        int saved_kinds[VIKING_COUNT][4];

        memcpy(saved_count, g_inv_count, sizeof(saved_count));
        memcpy(saved_kinds, g_inv_kinds, sizeof(saved_kinds));
        g_active = 0;
        g_inv_sel[0] = 0;
        g_inv_count[0] = 3;
        g_inv_kinds[0][0] = 10;
        g_inv_kinds[0][1] = 11;
        g_inv_kinds[0][2] = 12;
        inventory_move(-1, 0);
        ST_CHECK(g_inv_sel[0] == 1, "selecao 2x2 anda na horizontal");
        inventory_move(0, 1);
        ST_CHECK(g_inv_sel[0] == 3, "selecao 2x2 desce");
        g_inv_sel[0] = 1;
        ST_CHECK(inventory_use() == 1 && g_inv_count[0] == 2 && g_inv_kinds[0][1] == 12,
                 "usar item compacta o inventario");
        ST_CHECK(inventory_use() == 1 && g_inv_count[0] == 1, "usar de novo");
        memcpy(g_inv_count, saved_count, sizeof(saved_count));
        memcpy(g_inv_kinds, saved_kinds, sizeof(saved_kinds));
        g_inv_sel[0] = saved_sel;
        g_active = saved_active;
    }

    /* mapeamento de baixa confianca nunca age */
    {
        Entity e;
        memset(&e, 0, sizeof(e));
        e.active = 1;
        e.def.x = 100;
        e.def.y = 100;
        e.def.w = 8;
        e.def.h = 8;
        ST_CHECK(entity_update(&e, ROLE_ITEM, 1, 100, 100) == ENT_NONE,
                 "baixa confianca nao coleta");
        ST_CHECK(entity_update(&e, ROLE_ITEM, 0, 100, 100) == ENT_TAKEN,
                 "alta confianca coleta");
        ST_CHECK(entity_update(&e, ROLE_ENEMY, 1, 100, 100) == ENT_NONE,
                 "baixa confianca nao fere");
        ST_CHECK(entity_update(&e, ROLE_ENEMY, 0, 100, 100) == ENT_HIT,
                 "alta confianca fere");
    }

    /* espada so atinge mapeamento confiavel */
    {
        EntitySprite saved255 = g_entity_sprites[255], saved254 = g_entity_sprites[254];
        Entity *saved = g_entities;
        int saved_count = g_entity_count;
        Entity list[2];

        memset(list, 0, sizeof(list));
        memset(&g_entity_sprites[255], 0, sizeof(EntitySprite));
        memset(&g_entity_sprites[254], 0, sizeof(EntitySprite));
        g_entity_sprites[255].role = ROLE_ENEMY;
        g_entity_sprites[255].low_confidence = 1;
        g_entity_sprites[254].role = ROLE_ENEMY;
        g_entity_sprites[254].low_confidence = 0;
        list[0].active = 1;
        list[0].def.kind = 255;
        list[0].def.x = 50;
        list[0].def.y = 50;
        list[1].active = 1;
        list[1].def.kind = 254;
        list[1].def.x = 50;
        list[1].def.y = 50;
        g_entities = list;
        g_entity_count = 2;
        ST_CHECK(sword_attack(50, 50, 28) == 1 && list[0].active == 1 && list[1].active == 0,
                 "espada ignora baixa confianca");
        g_entities = saved;
        g_entity_count = saved_count;
        g_entity_sprites[255] = saved255;
        g_entity_sprites[254] = saved254;
    }

    if (out) {
        fprintf(out, "RESUMO: %d checks, %d falhas\n", checks, fails);
        fclose(out);
    }
    SDL_Log("selftest: %d checks, %d falhas", checks, fails);
    return fails;
}

#undef ST_CHECK

int main(int argc, char *argv[])
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Joystick *joy;
    SDL_Event event;
    SDL_Texture *texture = NULL;
    LevelInfo info = {0};
    int current = 0;
    int zoom = 2;
    int cam_x = 0, cam_y = 0;
    int done = 0;

    (void)argc;
    (void)argv;

    open_log();
    presentation_load();
    {
        FILE *flag = fopen(ASSET_ROOT "/selftest.flag", "r");
        if (flag) {
            int fails;
            fclose(flag);
            fails = run_self_test();
            if (g_log)
                fclose(g_log);
            return fails ? 1 : 0;
        }
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK) < 0) {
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
    build_char_map();

    if (!read_manifest())
        SDL_Log("assets/levels.txt nao encontrado (SD: sdmc:/switch/lost-vikings-2-nx)");
    else {
        int i;
        for (i = 0; i < g_level_count; i++) {
            if (strcmp(g_levels[i].short_name, "menu") == 0)
                g_title_texture = load_level(renderer, i, &g_title_info);
            else if (strcmp(g_levels[i].short_name, "logo_interplay_initial") == 0)
                g_logo_a_texture = load_level(renderer, i, &g_logo_a_info);
            else if (strcmp(g_levels[i].short_name, "logo_blizzard") == 0)
                g_logo_b_texture = load_level(renderer, i, &g_logo_b_info);
        }
    }
    if (texture)
        players_spawn(&info);
    if (list_sprites())
        load_sprites(renderer);
    load_entity_sprites(renderer);
    load_font(renderer);
    load_ui(renderer);
    load_hud(renderer);
    load_texts();
    if (list_sfx()) {
        g_sfx_land = sfx_by_name("blkland");
        g_sfx_hit = sfx_by_name("vikhit");
        g_sfx_pickup = sfx_by_name("pickup");
        g_sfx_sword = sfx_by_name("swrdsw2");
        SDL_Log("%d SFX disponiveis", g_sfx_count);
    }
    if (list_music())
        play_music(0);

    /* Start the six-second splash timer after asset loading is complete. */
    g_state_start = SDL_GetTicks();

    while (!done) {
        int reload = 0;
        int want_movie = 0;
        int want_snes_intro = 0;
        int movie_then_game = 0;

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_QUIT:
                done = 1;
                break;
            case SDL_KEYDOWN:
                if (g_state == STATE_COPYRIGHT || g_state == STATE_LOGO_A || g_state == STATE_LOGO_B) {
                    if (event.key.keysym.sym == SDLK_ESCAPE)
                        done = 1;
                    else if (g_state == STATE_COPYRIGHT)
                        set_state(STATE_LOGO_A);
                    else if (g_state == STATE_LOGO_A)
                        set_state(STATE_LOGO_B);
                    else {
                        g_title_start = 0;
                        set_state(STATE_TITLE);                    }
                    break;
                }
                if (g_state == STATE_TITLE) {
                    int sym = event.key.keysym.sym;
                    if (sym == SDLK_RETURN || sym == SDLK_SPACE || sym == SDLK_a) {
                        if (!g_fade_start)
                            g_fade_start = SDL_GetTicks();
                    } else if (sym == SDLK_v) {
                        want_movie = 1;
                    } else if (sym == SDLK_s) {
                        want_snes_intro = 1;
                    } else if (sym == SDLK_ESCAPE) {
                        done = 1;
                    }
                    break;
                }
                if (g_state == STATE_MENU) {
                    int sym = event.key.keysym.sym;
                    if (sym == SDLK_UP) {
                        g_menu = (g_menu + 2) % 3;
                    } else if (sym == SDLK_DOWN) {
                        g_menu = (g_menu + 1) % 3;
                    } else if (sym == SDLK_RETURN || sym == SDLK_SPACE || sym == SDLK_a) {
                        if (g_menu == 0) {
                            set_state(STATE_GAME);
                            request_opening(&want_movie, &want_snes_intro);
                            reload = 1;
                        }
                    } else if (sym == SDLK_ESCAPE || sym == SDLK_b) {
                        g_state = STATE_TITLE;
                        g_title_start = 0;
                    }
                    break;
                }
                if (g_paused) {
                    overlay_apply(overlay_key(event.key.keysym.sym), &done, &reload, &current);
                    break;
                }
                if (g_inventory) {
                    switch (event.key.keysym.sym) {
                    case SDLK_LEFT: inventory_move(-1, 0); break;
                    case SDLK_RIGHT: inventory_move(1, 0); break;
                    case SDLK_UP: inventory_move(0, -1); break;
                    case SDLK_DOWN: inventory_move(0, 1); break;
                    case SDLK_a: case SDLK_x: inventory_use(); break;
                    case SDLK_c: g_active = (g_active + 1) % VIKING_COUNT; break;
                    case SDLK_b: case SDLK_ESCAPE: g_inventory = 0; break;
                    default: break;
                    }
                    break;
                }
                switch (event.key.keysym.sym) {
                case SDLK_q: case SDLK_PAGEUP:
                    if (current > 0) { current--; reload = 1; }
                    break;
                case SDLK_e: case SDLK_PAGEDOWN:
                    current = next_level_index(current);
                    reload = 1;
                    break;
                case SDLK_LEFTBRACKET:
                    play_music((g_music_index - 1 + g_track_count) % g_track_count);
                    break;
                case SDLK_RIGHTBRACKET:
                    play_music((g_music_index + 1) % g_track_count);
                    break;
                case SDLK_p:
                    g_music_paused = !g_music_paused;
                    break;
                case SDLK_x:
                    inventory_use();
                    break;
                case SDLK_n:
                    if (g_sfx_count) {
                        g_sfx_index = (g_sfx_index + 1) % g_sfx_count;
                        play_sfx(g_sfx_index);
                    }
                    break;
                case SDLK_TAB:
                    zoom = zoom % 3 + 1;
                    break;
                case SDLK_c:
                    g_active = (g_active + 1) % VIKING_COUNT;
                    break;
                case SDLK_a:
                    operate(&info);
                    break;
                case SDLK_o:
                    g_show_objects = !g_show_objects;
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
                    if (g_state == STATE_COPYRIGHT || g_state == STATE_LOGO_A || g_state == STATE_LOGO_B) {
                        if (b == 0 || b == 10) {
                            if (g_state == STATE_COPYRIGHT)
                                set_state(STATE_LOGO_A);
                            else if (g_state == STATE_LOGO_A)
                                set_state(STATE_LOGO_B);
                            else {
                                g_title_start = 0;
                                set_state(STATE_TITLE);                            }
                        }
                        break;
                    }
                    if (g_state == STATE_TITLE) {
                        if (b == 0 || b == 10) {
                            if (!g_fade_start)
                                g_fade_start = SDL_GetTicks();
                        } else if (b == 3) { /* dev: intro DOS */
                            want_movie = 1;
                        } else if (b == 2) { /* dev: intro SNES */
                            want_snes_intro = 1;
                        }
                        break;
                    }
                    if (g_state == STATE_MENU) {
                        if (b == 13 || b == 8) { /* cima / ZL */
                            g_menu = (g_menu + 2) % 3;
                        } else if (b == 15) { /* baixo */
                            g_menu = (g_menu + 1) % 3;
                        } else if (b == 0 || b == 10 || b == 9) { /* A / Start / ZR (OK) */
                            if (g_menu == 0) {
                                set_state(STATE_GAME);
                                request_opening(&want_movie, &want_snes_intro);
                                reload = 1;
                            }
                        } else if (b == 1) { /* (B): volta */
                            g_state = STATE_TITLE;
                            g_title_start = 0;
                        }
                        break;
                    }
                    if (b == 10) { /* (+): abre e fecha a pausa */
                        g_paused = !g_paused;
                        g_overlay_sel = 0;
                        g_inventory = 0;
                        if (g_paused)
                            g_message = -1;
                    } else if (b == 11) { /* (-)/Back: inventario */
                        g_inventory = !g_inventory;
                        g_paused = 0;
                        if (g_inventory)
                            g_message = -1;
                    } else if (g_paused) {
                        int sym = overlay_sym_for_button(b);
                        if (sym)
                            overlay_apply(overlay_key(sym), &done, &reload, &current);
                    } else if (g_inventory) {
                        if (b == 1 || b == 11)
                            g_inventory = 0;
                        else if (b == 12)
                            inventory_move(-1, 0);
                        else if (b == 14)
                            inventory_move(1, 0);
                        else if (b == 13)
                            inventory_move(0, -1);
                        else if (b == 15)
                            inventory_move(0, 1);
                        else if (b == 0 || b == 2)
                            inventory_use();
                        else if (b == 6 || b == 7)
                            g_active = (g_active + 1) % VIKING_COUNT;
                    } else if (g_message >= 0) { /* mensagem aberta: A/B fecha */
                        if (b == 0 || b == 1)
                            g_message = -1;
                    } else if (b == 0) { /* (A): opera / fala */
                        operate(&info);
                    } else if (b == 2) { /* (X): usa o item selecionado */
                        inventory_use();
                    } else if (b == 8 && current > 0) { /* (ZL): nivel anterior */
                        current--;
                        reload = 1;
                    } else if (b == 9) { /* (ZR): proximo nivel do jogo */
                        current = next_level_index(current);
                        reload = 1;
                    } else if (b == 6 || b == 7) { /* (L)/(R): troca de viking */
                        g_active = (g_active + 1) % VIKING_COUNT;
                    } else if (b == 5) { /* R3: modo voo (debug) */
                        g_fly = !g_fly;
                    }
                }
                break;
            default:
                break;
            }
        }

        if ((g_state == STATE_COPYRIGHT || g_state == STATE_LOGO_A || g_state == STATE_LOGO_B) &&
            SDL_GetTicks() - g_state_start > 6000) {
            if (g_state == STATE_COPYRIGHT)
                set_state(STATE_LOGO_A);
            else if (g_state == STATE_LOGO_A)
                set_state(STATE_LOGO_B);
            else {
                g_title_start = 0;
                set_state(STATE_TITLE);            }
        }
        if (g_fade_start && SDL_GetTicks() - g_fade_start >= 500) {
            g_fade_start = 0;
            set_state(STATE_MENU);
            g_menu_start = SDL_GetTicks();
        }
        if (want_snes_intro)
            play_snes_intro(renderer);
        if (want_movie) {
            char path[512];
            int layered_played = 0;
            snprintf(path, sizeof(path), "%s/assets/fmv/intro.vb", g_root);
            if (g_presentation.profile == LV_PRESENTATION_HYBRID_3D &&
                g_presentation.dos_visuals_enabled)
                layered_played = play_hybrid_layered_opening(renderer, path);
            if (!layered_played)
                play_movie(renderer, path);
            if (movie_then_game) {
                g_state = STATE_GAME;
                reload = 1;
            }
        }
        if (reload) {
            if (texture)
                SDL_DestroyTexture(texture);
            SDL_free(info.attrs);
            info.attrs = NULL;
            SDL_free(info.objects);
            info.objects = NULL;
            texture = load_level(renderer, current, &info);
            cam_x = cam_y = 0;
            g_message = -1;
            players_spawn(&info);
            entities_from_level(&info);
        }

        if (g_state == STATE_COPYRIGHT) {
            draw_copyright(renderer);
        } else if (g_state == STATE_LOGO_A) {
            draw_level_screen(renderer, g_logo_a_texture, &g_logo_a_info, -1);
        } else if (g_state == STATE_LOGO_B) {
            draw_level_screen(renderer, g_logo_b_texture, &g_logo_b_info, 40);
        } else if (g_state == STATE_TITLE) {
            draw_title(renderer);
        } else if (g_state == STATE_MENU) {
            draw_menu(renderer);
        } else if (texture && info.width > 0 && info.height > 0) {
            const Uint8 *keys = SDL_GetKeyboardState(NULL);
            int ax = joy ? SDL_JoystickGetAxis(joy, 0) : 0;
            int ay = joy ? SDL_JoystickGetAxis(joy, 1) : 0;
            int speed = 3;
            int pdx = 0, pdy = 0;
            SDL_Rect src, dst;
            int view_w, view_h;

            if (ax < -12000) pdx = -speed;
            else if (ax > 12000) pdx = speed;
            if (ay < -12000) pdy = -speed;
            else if (ay > 12000) pdy = speed;
            if (keys[SDL_SCANCODE_LEFT]) pdx = -speed;
            if (keys[SDL_SCANCODE_RIGHT]) pdx = speed;
            if (keys[SDL_SCANCODE_UP]) pdy = -speed;
            if (keys[SDL_SCANCODE_DOWN]) pdy = speed;
            if (joy) {
                if (SDL_JoystickGetButton(joy, 12)) pdx = -speed;
                if (SDL_JoystickGetButton(joy, 14)) pdx = speed;
                if (SDL_JoystickGetButton(joy, 13)) pdy = -speed;
                if (SDL_JoystickGetButton(joy, 15)) pdy = speed;
            }
            if (pdx < 0)
                g_facing = SDL_FLIP_HORIZONTAL;
            else if (pdx > 0)
                g_facing = SDL_FLIP_NONE;
            {
                static int prev_b, prev_y;
                int b_held = keys[SDL_SCANCODE_B] || keys[SDL_SCANCODE_Z] ||
                             keys[SDL_SCANCODE_SPACE] ||
                             (joy && SDL_JoystickGetButton(joy, 1));
                int y_held = keys[SDL_SCANCODE_Y] ||
                             (joy && SDL_JoystickGetButton(joy, 3));
                int b_pressed = b_held && !prev_b;
                int y_pressed = y_held && !prev_y;
                int frozen = (g_paused && g_pause_on_menu) || g_inventory || g_message >= 0;
                int attack = 0, jump_impulse = 0, air_impulse = 0;
                AbilityState *ab = &g_abilities[g_active];

                prev_b = b_held;
                prev_y = y_held;
                g_moving = !frozen && (pdx != 0 || pdy != 0);
                if (!frozen) {
                    ability_tick(ab);
                    ability_hold(ab, b_held, keys[SDL_SCANCODE_DOWN] ||
                                 (joy && SDL_JoystickGetButton(joy, 15)) || ay > 12000);
                    speed = ability_speed(ab);
                    if (pdx < 0) pdx = -speed;
                    else if (pdx > 0) pdx = speed;
                    if (b_pressed) {
                        int act = viking_action(g_active);
                        if (act == ACT_JUMP) {
                            int imp = ability_jump(ab, g_vikings[g_active].on_ground);
                            if (g_vikings[g_active].on_ground)
                                jump_impulse = imp;
                            else
                                air_impulse = imp;
                        } else if (act == ACT_SWORD) {
                            attack = sword_attack(g_vikings[g_active].x + PLAYER_W / 2,
                                                  g_vikings[g_active].y + PLAYER_H / 2,
                                                  ability_attack_range(ab));
                        }
                    }
                    if (y_pressed) {
                        int boost = ability_special(ab, g_vikings[g_active].on_ground,
                                                    g_vikings[g_active].vy > 0);
                        if (boost > 0)
                            air_impulse = boost;
                        if (g_active == VIKING_BAELOG && !attack)
                            attack = sword_attack(g_vikings[g_active].x + PLAYER_W / 2,
                                                  g_vikings[g_active].y + PLAYER_H / 2,
                                                  ability_attack_range(ab));
                    }
                    if (g_fly) { /* modo de depuracao: voa livre pelo mapa */
                        g_vikings[g_active].x += pdx * 2;
                        g_vikings[g_active].y += pdy * 2;
                        if (g_vikings[g_active].x < 0)
                            g_vikings[g_active].x = 0;
                        if (g_vikings[g_active].y < 0)
                            g_vikings[g_active].y = 0;
                        if (g_vikings[g_active].x > info.width - PLAYER_W)
                            g_vikings[g_active].x = info.width - PLAYER_W;
                        if (g_vikings[g_active].y > info.height - PLAYER_H)
                            g_vikings[g_active].y = info.height - PLAYER_H;
                        g_vikings[g_active].vy = 0;
                    } else {
                        player_update(&info, &g_vikings[g_active], pdx, jump_impulse,
                                      ability_hitbox_h(ab));
                        if (air_impulse > 0) {
                            g_vikings[g_active].vy = -air_impulse;
                            g_vikings[g_active].on_ground = 0;
                        }
                        g_vikings[g_active].vy = ability_glide(ab, g_vikings[g_active].vy);
                        if (g_vikings[g_active].on_ground)
                            ability_grounded(ab);
                    }
                }
            }
            {
                int i;
                int px = g_vikings[g_active].x + PLAYER_W / 2;
                int py = g_vikings[g_active].y + PLAYER_H / 2;
                uint64_t best = UINT64_C(1600);
                g_near_box = -1;
                for (i = 0; i < g_entity_count; i++) {
                    Entity *e = &g_entities[i];
                    int ddx, ddy;
                    uint64_t dist;
                    if (!e->active || (e->text_pos < 0 && !entity_is_key(e)))
                        continue;
                    ddx = e->def.x - px; /* x,y são o centro do objeto */
                    ddy = e->def.y - py;
                    dist = lv_physics_distance_squared(ddx, ddy);
                    if (dist < best) {
                        best = dist;
                        g_near_box = i;
                    }
                }
            }
            if (pdx > 0 && g_vikings[g_active].x >= info.width - PLAYER_W - 1 &&
                g_level_count > 0) {
                /* saiu pela borda direita: segue a ordem do jogo */
                current = next_level_index(current);
                if (texture)
                    SDL_DestroyTexture(texture);
                SDL_free(info.attrs);
                info.attrs = NULL;
                SDL_free(info.objects);
                info.objects = NULL;
                texture = load_level(renderer, current, &info);
                players_spawn(&info);
                entities_from_level(&info);
                cam_x = cam_y = 0;
                continue;
            }

            view_w = SCREEN_W / zoom;
            view_h = SCREEN_H / zoom;
            if (view_w > info.width)
                view_w = info.width;
            if (view_h > info.height)
                view_h = info.height;
            cam_x = g_vikings[g_active].x + PLAYER_W / 2 - view_w / 2;
            cam_y = g_vikings[g_active].y + PLAYER_H / 2 - view_h / 2;
            if (cam_x > info.width - view_w) cam_x = info.width - view_w;
            if (cam_y > info.height - view_h) cam_y = info.height - view_h;
            if (cam_x < 0) cam_x = 0;
            if (cam_y < 0) cam_y = 0;

            src.x = cam_x;
            src.y = cam_y;
            src.w = view_w;
            src.h = view_h;
            {
                int output_w = SCREEN_W, output_h = SCREEN_H;
                LvViewport viewport;
                if (SDL_GetRendererOutputSize(renderer, &output_w, &output_h) == 0 &&
                    lv_presentation_viewport(view_w, view_h, output_w, output_h,
                                             g_presentation.scale, &viewport)) {
                    dst.x = viewport.x;
                    dst.y = viewport.y;
                    dst.w = viewport.width;
                    dst.h = viewport.height;
                } else {
                    dst.x = (SCREEN_W - view_w * zoom) / 2;
                    dst.y = (SCREEN_H - view_h * zoom) / 2;
                    dst.w = view_w * zoom;
                    dst.h = view_h * zoom;
                }
            }

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, &src, &dst);
            {
                int i;
                int px = g_vikings[g_active].x + PLAYER_W / 2;
                int py = g_vikings[g_active].y + PLAYER_H / 2;
                int exit_level = 0;
                static int drawn_x[128], drawn_y[128];
                int drawn = 0;
                int pass;
                for (pass = 0; pass < 2; pass++) {
                for (i = 0; i < g_entity_count; i++) {
                    Entity *e = &g_entities[i];
                    EntitySprite *es;
                    SDL_Rect r;
                    int role = (e->def.kind >= 0 && e->def.kind < 256)
                                   ? g_entity_sprites[e->def.kind].role : ROLE_OTHER;
                    int low = (e->def.kind >= 0 && e->def.kind < 256)
                                  ? g_entity_sprites[e->def.kind].low_confidence : 0;
                    int act = entity_update(e, role, low, px, py);
                    int dup = 0, j;
                    if (pass == 0 && low)
                        continue; /* primeira passada: so alta confianca */
                    if (pass == 1 && !low)
                        continue;
                    if (act == ENT_TAKEN) {
                        inventory_add(e->def.kind);
                        e->active = 0;
                        if (g_sfx_pickup >= 0)
                            play_sfx(g_sfx_pickup);
                    } else if (act == ENT_EXIT) {
                        exit_level = 1;
                    } else if (act == ENT_HIT) {
                        VPlayer *v = &g_vikings[g_active];
                        int shielding = ability_blocks(&g_abilities[g_active]);
                        if (!shielding && SDL_GetTicks() >= v->invuln) {
                            v->hp--;
                            v->invuln = SDL_GetTicks() + 1000;
                            if (g_sfx_hit >= 0)
                                play_sfx(g_sfx_hit);
                            if (v->hp <= 0) {
                                v->hp = 3;
                                v->x = v->spawn_x;
                                v->y = v->spawn_y;
                                v->vy = 0;
                            } else {
                                v->x += (v->x < e->def.x) ? -8 : 8;
                                v->vy = -4;
                            }
                        }
                    }
                    if (!e->active)
                        continue;
                    if (role == ROLE_CHARACTER)
                        continue; /* frames de personagem sao marcadores, nao props */
                    if (e->def.kind < 0 || e->def.kind >= 256)
                        continue;
                    es = &g_entity_sprites[e->def.kind];
                    if (!es->texture)
                        continue;
                    for (j = 0; j < drawn; j++) { /* evita empilhar no mesmo ponto */
                        int dx = drawn_x[j] - e->def.x;
                        int dy = drawn_y[j] - e->def.y;
                        if (lv_physics_distance_squared(dx, dy) < UINT64_C(16)) {
                            dup = 1;
                            break;
                        }
                    }
                    if (dup)
                        continue;
                    if (drawn < 128) {
                        drawn_x[drawn] = e->def.x;
                        drawn_y[drawn] = e->def.y;
                        drawn++;
                    }
                    r.x = dst.x + (e->def.x - es->w / 2 - cam_x) * zoom;
                    r.y = dst.y + (e->def.y - es->h / 2 - cam_y) * zoom;
                    r.w = es->w * zoom;
                    r.h = es->h * zoom;
                    SDL_RenderCopy(renderer, es->texture, NULL, &r);
                }
                }
                if (exit_level) { /* porta/saida: vai para o proximo nivel */
                    current = next_level_index(current);
                    if (texture)
                        SDL_DestroyTexture(texture);
                    SDL_free(info.attrs);
                    info.attrs = NULL;
                    SDL_free(info.objects);
                    info.objects = NULL;
                    texture = load_level(renderer, current, &info);
                    players_spawn(&info);
                    entities_from_level(&info);
                    cam_x = cam_y = 0;
                    continue;
                }
            }
            if (g_char_count > 0) {
                int vi;
                for (vi = 0; vi < VIKING_COUNT; vi++) {
                    VPlayer *v = &g_vikings[vi];
                    SpriteStrip *s;
                    int frame;
                    SDL_Rect ssrc, sdst;
                    if (v->strip < 0 || v->strip >= g_char_count)
                        continue;
                    s = &g_chars[v->strip];
                    frame = (vi == g_active && g_moving)
                                ? (SDL_GetTicks() / 100) % s->frame_count : 0;
                    ssrc.x = 0;
                    ssrc.y = frame * s->frame_h;
                    ssrc.w = s->frame_w;
                    ssrc.h = s->frame_h;
                    sdst.x = dst.x + (v->x + PLAYER_W / 2 - 16 - cam_x) * zoom;
                    sdst.y = dst.y + (v->y + PLAYER_H - 32 - cam_y) * zoom;
                    sdst.w = s->frame_w * zoom;
                    sdst.h = s->frame_h * zoom;
                    SDL_RenderCopyEx(renderer, s->texture, &ssrc, &sdst, 0, NULL,
                                     vi == g_active ? g_facing : SDL_FLIP_NONE);
                }
            }
            if (g_near_box >= 0 && g_message < 0) {
                LevelObject *o = &info.objects[g_near_box];
                SDL_Rect r = {dst.x + (o->x - cam_x) * zoom,
                              dst.y + (o->y - cam_y) * zoom,
                              o->w * zoom, o->h * zoom};
                SDL_SetRenderDrawColor(renderer, 255, 220, 60, 255);
                SDL_RenderDrawRect(renderer, &r);
            }
            if (g_show_objects) {
                static const Uint8 obj_colors[8][3] = {
                    {255, 80, 80}, {80, 255, 80}, {80, 160, 255}, {255, 255, 80},
                    {255, 80, 255}, {80, 255, 255}, {255, 160, 80}, {200, 120, 255},
                };
                int i;
                for (i = 0; i < info.object_count; i++) {
                    LevelObject *o = &info.objects[i];
                    const Uint8 *col = obj_colors[(o->param1 * 7 + 3) % 8];
                    SDL_Rect r = {dst.x + (o->x - cam_x) * zoom,
                                  dst.y + (o->y - cam_y) * zoom,
                                  o->w * zoom, o->h * zoom};
                    char num[12];
                    SDL_SetRenderDrawColor(renderer, col[0], col[1], col[2], 255);
                    SDL_RenderDrawRect(renderer, &r);
                    snprintf(num, sizeof(num), "%d/%d/%d", o->kind,
                             o->param1, o->param2);
                    draw_text(renderer, r.x, r.y, 1, num);
                }
            }
        } else {
            SDL_Rect full = {0, 0, SCREEN_W, SCREEN_H};
            SDL_SetRenderDrawColor(renderer, 120, 20, 20, 255);
            SDL_RenderClear(renderer);
            SDL_RenderFillRect(renderer, &full);
        }
        if (g_state == STATE_GAME && g_level_count > 0) {
            SDL_Rect bar = {0, SCREEN_H - 6, SCREEN_W, 6};
            SDL_Rect fill = {0, SCREEN_H - 6, SCREEN_W * (current + 1) / g_level_count, 6};
            SDL_SetRenderDrawColor(renderer, 50, 50, 50, 255);
            SDL_RenderFillRect(renderer, &bar);
            SDL_SetRenderDrawColor(renderer, 90, 200, 120, 255);
            SDL_RenderFillRect(renderer, &fill);
            if (g_font) {
                char caption[64];
                char line[96];
                int top = g_bar_bottom ? 0 : BAR_H;
                draw_hud(renderer);
                level_caption(current, caption, sizeof(caption));
                snprintf(line, sizeof(line), "%d/%d %s", current + 1, g_level_count, caption);
                draw_text(renderer, 12, 12 + top, 2, line);
                snprintf(line, sizeof(line), "HP %d  CHAVES %d", g_vikings[g_active].hp, g_key_count);
                draw_text(renderer, 12, 36 + top, 2, line);
                if (g_fly)
                    draw_text(renderer, 12, 60 + top, 2, "FLY");
                if (g_sfx_label[0])
                    draw_text(renderer, 12, 84 + top, 2, g_sfx_label);
            }
        }
        if (g_paused)
            draw_overlay(renderer);
        else if (g_inventory)
            draw_inventory(renderer);
        draw_message(renderer);
        SDL_RenderPresent(renderer);
    }

    if (texture)
        SDL_DestroyTexture(texture);
    SDL_free(info.attrs);
    SDL_free(info.objects);
    SDL_free(g_entities);
    {
        int i;
        for (i = 0; i < g_text_count; i++)
            SDL_free(g_texts[i].text);
        SDL_free(g_texts);
    }
    if (g_font)
        SDL_DestroyTexture(g_font);
    if (g_title_texture)
        SDL_DestroyTexture(g_title_texture);
    {
        int i;
        for (i = 0; i < g_char_count; i++)
            SDL_DestroyTexture(g_chars[i].texture);
    }
    {
        int i;
        for (i = 0; i < 256; i++)
            if (g_entity_sprites[i].texture)
                SDL_DestroyTexture(g_entity_sprites[i].texture);
    }
    if (g_audio)
        SDL_CloseAudioDevice(g_audio);
    SDL_free(g_music.pcm);
    {
        int i;
        for (i = 0; i < MAX_VOICES; i++)
            SDL_free(g_voices[i].buf);
    }
    if (joy)
        SDL_JoystickClose(joy);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (g_log)
        fclose(g_log);
    return 0;
}

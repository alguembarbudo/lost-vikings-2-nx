/*
 * Host tests for the LVM2 runtime: includes the real engine/source/main.c,
 * injects SDL/allocation failures and drives the real main loop headless.
 * Run with tests/run_runtime_faults.sh (POSIX, needs SDL2 dev files).
 */
#include <SDL.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>


/* Synthetic WAV source for direct load_audio()/play_music() tests. */
static int g_fake_wav_fail;
static Uint32 g_fake_wav_reported_len;
static size_t g_fake_wav_alloc_len;
static SDL_AudioSpec g_fake_wav_spec;
static int g_fake_wav_free_calls;

static Uint8 *t_LoadWAV(const char *file, SDL_AudioSpec *spec,
                        Uint8 **audio_buf, Uint32 *audio_len)
{
    size_t allocation = g_fake_wav_alloc_len ? g_fake_wav_alloc_len : 1;
    (void)file;

    if (g_fake_wav_fail) {
        SDL_SetError("injected WAV load failure");
        return NULL;
    }

    *spec = g_fake_wav_spec;
    *audio_buf = SDL_malloc(allocation);
    if (!*audio_buf) {
        SDL_SetError("injected WAV source allocation failure");
        return NULL;
    }
    SDL_memset(*audio_buf, 0x80, allocation);
    *audio_len = g_fake_wav_reported_len;
    return *audio_buf;
}

static void t_FreeWAV(Uint8 *buffer)
{
    g_fake_wav_free_calls++;
    SDL_free(buffer);
}

static void fake_wav_configure(Uint16 format, int rate, Uint32 reported_len)
{
    SDL_zero(g_fake_wav_spec);
    g_fake_wav_spec.freq = rate;
    g_fake_wav_spec.format = format;
    g_fake_wav_spec.channels = 1;
    g_fake_wav_reported_len = reported_len;
    g_fake_wav_alloc_len =
        reported_len > 4096 || reported_len == 0 ? 64 : reported_len;
    g_fake_wav_fail = 0;
    g_fake_wav_free_calls = 0;
}

#define BIG_REQUEST ((size_t)64 * 1024 * 1024)

static int g_fail_create, g_fail_update, g_fail_convert;
static int g_fail_malloc_at, g_malloc_calls, g_big_requests;
static int g_live_textures, g_probe_draws;
static SDL_Texture *g_probe_texture;
static int (*g_script)(SDL_Event *ev);

static SDL_Texture *t_CreateTexture(SDL_Renderer *r, Uint32 f, int a, int w, int h)
{
    SDL_Texture *t;
    if (g_fail_create) { SDL_SetError("injected"); return NULL; }
    t = SDL_CreateTexture(r, f, a, w, h);
    if (t) g_live_textures++;
    return t;
}
static void t_DestroyTexture(SDL_Texture *t)
{
    if (t) g_live_textures--;
    SDL_DestroyTexture(t);
}
static int t_UpdateTexture(SDL_Texture *t, const SDL_Rect *r, const void *p, int pitch)
{
    if (g_fail_update) return SDL_SetError("injected");
    return SDL_UpdateTexture(t, r, p, pitch);
}
static void *t_malloc(size_t n)
{
    g_malloc_calls++;
    if (n > BIG_REQUEST) { g_big_requests++; return NULL; }
    if (g_malloc_calls == g_fail_malloc_at) return NULL;
    return SDL_malloc(n);
}
static int t_ConvertAudio(SDL_AudioCVT *c)
{
    return g_fail_convert ? SDL_SetError("injected") : SDL_ConvertAudio(c);
}
static SDL_Renderer *t_CreateRenderer(SDL_Window *w, int i, Uint32 flags)
{
    (void)flags;
    return SDL_CreateRenderer(w, i, SDL_RENDERER_SOFTWARE);
}
static int t_RenderCopy(SDL_Renderer *r, SDL_Texture *t, const SDL_Rect *s, const SDL_Rect *d)
{
    if (t && t == g_probe_texture) g_probe_draws++;
    return SDL_RenderCopy(r, t, s, d);
}
static int t_PollEvent(SDL_Event *ev)
{
    return g_script ? g_script(ev) : SDL_PollEvent(ev);
}

#undef SDL_LoadWAV
#define SDL_LoadWAV t_LoadWAV
#define SDL_FreeWAV t_FreeWAV
#define SDL_CreateTexture t_CreateTexture
#define SDL_DestroyTexture t_DestroyTexture
#define SDL_UpdateTexture t_UpdateTexture
#define SDL_malloc t_malloc
#define SDL_ConvertAudio t_ConvertAudio
#define SDL_CreateRenderer t_CreateRenderer
#define SDL_RenderCopy t_RenderCopy
#define SDL_PollEvent t_PollEvent
#undef main
#define main lv2_app_main
#include "../engine/source/main.c"
#undef main
#undef SDL_LoadWAV
#undef SDL_FreeWAV
#undef SDL_CreateTexture
#undef SDL_DestroyTexture
#undef SDL_UpdateTexture
#undef SDL_malloc
#undef SDL_ConvertAudio
#undef SDL_CreateRenderer
#undef SDL_RenderCopy
#undef SDL_PollEvent

static int g_failures;
#define CHECK(c) do { if (!(c)) { g_failures++; \
    fprintf(stderr, "    CHECK falhou (linha %d): %s\n", __LINE__, #c); } } while (0)

/* ------------------------------------------------------------ fixtures */

typedef struct { int x, y, w, h, kind, p1, p2; } Obj;

static void put16(Uint8 *p, int v) { p[0] = (Uint8)v; p[1] = (Uint8)(v >> 8); }

/* 20x20 tiles of 16 px, one empty tile, two colors. */
static size_t make_level(Uint8 *out, const Obj *objs, int n)
{
    size_t off = 24 + 6 + 20 * 20 * 2 + 256;
    int i;
    memset(out, 0, off + 2 + (size_t)n * 14);
    memcpy(out, "LVM2", 4);
    put16(out + 4, 320); put16(out + 6, 320); put16(out + 8, 16);
    put16(out + 10, 20); put16(out + 12, 20); put16(out + 14, 1);
    put16(out + 16, 2);
    out[22] = 8;
    put16(out + off, n);
    off += 2;
    for (i = 0; i < n; i++, off += 14) {
        const int v[7] = {objs[i].x, objs[i].y, objs[i].w, objs[i].h,
                          objs[i].kind, objs[i].p1, objs[i].p2};
        int k;
        for (k = 0; k < 7; k++) put16(out + off + k * 2, v[k]);
    }
    return off;
}

static void write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(data, 1, n, f) != n) { perror(path); exit(2); }
    fclose(f);
}

/* ------------------------------------------------ build_level_texture */

static SDL_Surface *g_surface;
static SDL_Renderer *g_renderer;

static SDL_Renderer *soft_renderer(void)
{
    g_surface = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32, SDL_PIXELFORMAT_ARGB8888);
    g_renderer = SDL_CreateSoftwareRenderer(g_surface);
    if (!g_renderer) exit(2);
    return g_renderer;
}

static void drop_renderer(void)
{
    SDL_DestroyRenderer(g_renderer);
    SDL_FreeSurface(g_surface);
    SDL_Quit();
}

static int is_empty(const LevelInfo *i)
{
    return i->width == 0 && i->height == 0 && i->tile_px == 0 &&
           i->map_w == 0 && i->map_h == 0 && !i->attrs && !i->objects &&
           i->object_count == 0;
}

static void case_level_ok(void)
{
    static const Obj o = {100, -5, 8, 8, 29, 32, 0};
    Uint8 data[2048];
    size_t n = make_level(data, &o, 1);
    LevelInfo info = {0};
    SDL_Texture *t = build_level_texture(soft_renderer(), data, n, &info);
    CHECK(t && info.width == 320 && info.height == 320 && info.map_w == 20);
    CHECK(info.attrs && info.object_count == 1 && info.objects[0].y == -5);
    t_DestroyTexture(t);
    SDL_free(info.attrs);
    SDL_free(info.objects);
    drop_renderer();
}

static void level_failure(int create, int update, int malloc_at, size_t cut)
{
    static const Obj o = {100, 100, 8, 8, 29, 32, 0};
    Uint8 data[2048];
    size_t n = make_level(data, &o, 1);
    LevelInfo info = {0};
    SDL_Renderer *r = soft_renderer();
    g_fail_create = create;
    g_fail_update = update;
    g_fail_malloc_at = malloc_at;
    g_malloc_calls = 0;
    CHECK(build_level_texture(r, data, n - cut, &info) == NULL);
    CHECK(is_empty(&info));
    CHECK(g_live_textures == 0);
    drop_renderer();
}
static void case_level_create(void) { level_failure(1, 0, 0, 0); }
static void case_level_update(void) { level_failure(0, 1, 0, 0); }
static void case_level_img(void) { level_failure(0, 0, 1, 0); }
static void case_level_attrs(void) { level_failure(0, 0, 2, 0); }
static void case_level_objects(void) { level_failure(0, 0, 3, 0); }
static void case_level_truncated(void) { level_failure(0, 0, 0, 1); }

static void case_load_missing_file(void)
{
    LevelInfo info;
    memset(&info, 0xAA, sizeof(info)); /* stack garbage, as in a fresh caller */
    snprintf(g_root, sizeof(g_root), "/nonexistent");
    snprintf(g_levels[0].file, sizeof(g_levels[0].file), "no.lvm");
    g_level_count = 1;
    CHECK(load_level(soft_renderer(), 0, &info) == NULL);
    CHECK(is_empty(&info));
    drop_renderer();
}

/* ------------------------------------------------- movie_audio_start */

static Uint8 g_pcm[4096];

static void audio_init(void)
{
    memset(g_pcm, 0x90, sizeof(g_pcm));
    if (SDL_Init(SDL_INIT_AUDIO) < 0 || !open_audio(22050)) exit(2);
}
static void audio_done(void)
{
    movie_audio_stop();
    SDL_CloseAudioDevice(g_audio);
    SDL_Quit();
}
static int nothing_published(void)
{
    int r;
    SDL_LockAudioDevice(g_audio);
    r = !g_movie.pcm && !g_movie.len && !g_movie_active;
    SDL_UnlockAudioDevice(g_audio);
    return r;
}

static void case_audio_ok(void)
{
    audio_init();
    movie_audio_start(g_pcm, sizeof(g_pcm), 11025);
    SDL_LockAudioDevice(g_audio);
    CHECK(g_movie.pcm && g_movie.len >= sizeof(g_pcm) * 3 && g_movie.len % 2 == 0);
    SDL_UnlockAudioDevice(g_audio);
    movie_audio_stop();
    CHECK(nothing_published());
    audio_done();
}
static void case_audio_convert_fails(void)
{
    audio_init();
    g_fail_convert = 1;
    movie_audio_start(g_pcm, sizeof(g_pcm), 11025);
    CHECK(nothing_published());
    audio_done();
}
static void case_audio_alloc_fails(void)
{
    audio_init();
    g_malloc_calls = 0;
    g_fail_malloc_at = 1;
    movie_audio_start(g_pcm, sizeof(g_pcm), 11025);
    CHECK(nothing_published());
    audio_done();
}
static void case_audio_bad_rate(void)
{
    audio_init();
    movie_audio_start(g_pcm, sizeof(g_pcm), 0);
    movie_audio_start(g_pcm, sizeof(g_pcm), -1);
    movie_audio_start(NULL, sizeof(g_pcm), 11025);
    movie_audio_start(g_pcm, 0, 11025);
    CHECK(nothing_published());
    audio_done();
}
/* len * len_mult must fit SDL's int fields; rejection happens before any
 * allocation, so the oversized lengths never touch the small buffer. */
static void case_audio_oversize(void)
{
    audio_init();
    g_malloc_calls = 0;
    movie_audio_start(g_pcm, (size_t)INT_MAX + 1, 11025);
    movie_audio_start(g_pcm, SIZE_MAX, 11025);
    movie_audio_start(g_pcm, (size_t)INT_MAX, 11025);
    movie_audio_start(g_pcm, (size_t)INT_MAX / 2 + 1, 11025);
    CHECK(g_malloc_calls == 0 && g_big_requests == 0);
    CHECK(nothing_published());
    audio_done();
}
static void case_audio_stress(void)
{
    int i;
    audio_init();
    for (i = 0; i < 300; i++) {
        movie_audio_start(g_pcm, sizeof(g_pcm), i % 2 ? 11025 : 44100);
        if (i % 3 == 0) movie_audio_stop();
        if (i % 25 == 0) SDL_Delay(30);
    }
    audio_done();
}

/* ------------------------------------------------------------- load_audio */

static void loader_init(void)
{
    if (SDL_Init(SDL_INIT_AUDIO) < 0) exit(2);
}

static void case_load_audio_passthrough(void)
{
    Uint8 *pcm = (Uint8 *)1;
    Uint32 len = 123;
    int rate = 123;
    loader_init();
    fake_wav_configure(AUDIO_S16SYS, 22050, 64);
    CHECK(load_audio("synthetic.wav", &pcm, &len, &rate, 0));
    CHECK(pcm && len == 64 && rate == 22050 && (len & 1u) == 0);
    CHECK(g_fake_wav_free_calls == 1);
    SDL_free(pcm);
    SDL_Quit();
}

static void case_load_audio_convert_ok(void)
{
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    loader_init();
    fake_wav_configure(AUDIO_U8, 11025, 128);
    CHECK(load_audio("synthetic.wav", &pcm, &len, &rate, 22050));
    CHECK(pcm && len > 128 && (len & 1u) == 0 && rate == 22050);
    CHECK(g_fake_wav_free_calls == 1);
    SDL_free(pcm);
    SDL_Quit();
}

static void case_load_audio_missing(void)
{
    Uint8 *pcm = (Uint8 *)1;
    Uint32 len = 123;
    int rate = 123;
    loader_init();
    fake_wav_configure(AUDIO_U8, 11025, 128);
    g_fake_wav_fail = 1;
    CHECK(!load_audio("missing.wav", &pcm, &len, &rate, 22050));
    CHECK(!pcm && len == 0 && rate == 0);
    CHECK(g_fake_wav_free_calls == 0);
    SDL_Quit();
}

static void case_load_audio_bad_rate(void)
{
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    loader_init();
    fake_wav_configure(AUDIO_U8, 0, 128);
    CHECK(!load_audio("bad-rate.wav", &pcm, &len, &rate, 0));
    CHECK(!pcm && len == 0 && rate == 0);
    CHECK(g_fake_wav_free_calls == 1);
    SDL_Quit();
}

static void case_load_audio_convert_fails(void)
{
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    loader_init();
    fake_wav_configure(AUDIO_U8, 11025, 128);
    g_fail_convert = 1;
    CHECK(!load_audio("convert-fail.wav", &pcm, &len, &rate, 22050));
    CHECK(!pcm && len == 0 && rate == 0);
    CHECK(g_fake_wav_free_calls == 1);
    g_fail_convert = 0;
    SDL_Quit();
}

static void case_load_audio_alloc_fails(void)
{
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    loader_init();
    fake_wav_configure(AUDIO_U8, 11025, 128);
    g_malloc_calls = 0;
    g_fail_malloc_at = 1;
    CHECK(!load_audio("alloc-fail.wav", &pcm, &len, &rate, 22050));
    CHECK(!pcm && len == 0 && rate == 0);
    CHECK(g_fake_wav_free_calls == 1);
    g_fail_malloc_at = 0;
    SDL_Quit();
}

static void case_load_audio_oversize(void)
{
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    loader_init();
    fake_wav_configure(AUDIO_U8, 11025, LV_AUDIO_MAX_BUFFER_BYTES + 1u);
    g_malloc_calls = 0;
    CHECK(!load_audio("oversize.wav", &pcm, &len, &rate, 22050));
    CHECK(!pcm && len == 0 && rate == 0);
    CHECK(g_malloc_calls == 0 && g_fake_wav_free_calls == 1);
    SDL_Quit();
}

static void case_load_audio_odd_pcm(void)
{
    Uint8 *pcm = NULL;
    Uint32 len = 0;
    int rate = 0;
    loader_init();
    fake_wav_configure(AUDIO_S16SYS, 22050, 63);
    CHECK(!load_audio("odd-pcm.wav", &pcm, &len, &rate, 0));
    CHECK(!pcm && len == 0 && rate == 0);
    CHECK(g_fake_wav_free_calls == 1);
    SDL_Quit();
}

static void case_play_music_load_failure_preserves_track(void)
{
    Uint8 *old_pcm;
    audio_init();
    old_pcm = SDL_malloc(512);
    CHECK(old_pcm != NULL);
    if (!old_pcm) {
        SDL_CloseAudioDevice(g_audio);
        g_audio = 0;
        SDL_Quit();
        return;
    }
    SDL_memset(old_pcm, 0, 512);
    g_track_count = 2;
    snprintf(g_track_names[0], sizeof(g_track_names[0]), "current.wav");
    snprintf(g_track_names[1], sizeof(g_track_names[1]), "broken.wav");
    snprintf(g_root, sizeof(g_root), "/synthetic");
    SDL_LockAudioDevice(g_audio);
    g_music.pcm = old_pcm;
    g_music.len = 512;
    g_music.rate = g_audio_rate;
    g_music_pos = 10;
    g_music_index = 0;
    g_music_paused = 1; /* Keep the cursor stable while the test checks it. */
    SDL_UnlockAudioDevice(g_audio);

    fake_wav_configure(AUDIO_U8, 11025, 128);
    g_fake_wav_fail = 1;
    play_music(1);

    SDL_LockAudioDevice(g_audio);
    CHECK(g_music.pcm == old_pcm && g_music.len == 512);
    CHECK(g_music.rate == g_audio_rate && g_music_index == 0);
    CHECK(g_music_pos == 10 && g_music_paused == 1);
    SDL_UnlockAudioDevice(g_audio);

    SDL_CloseAudioDevice(g_audio);
    g_audio = 0;
    g_audio_rate = 0;
    SDL_free(old_pcm);
    g_music.pcm = NULL;
    g_music.len = 0;
    g_music_pos = 0;
    SDL_Quit();
}

/* Exercise the live callback while play_music() repeatedly swaps tracks. */
static void case_play_music_swap_stress(void)
{
    int i;
    audio_init();
    fake_wav_configure(AUDIO_U8, 11025, 256);
    g_track_count = 2;
    snprintf(g_track_names[0], sizeof(g_track_names[0]), "first.wav");
    snprintf(g_track_names[1], sizeof(g_track_names[1]), "second.wav");
    snprintf(g_root, sizeof(g_root), "/synthetic");
    SDL_LockAudioDevice(g_audio);
    g_music.pcm = NULL;
    g_music.len = 0;
    g_music.rate = 0;
    g_music_pos = 0;
    g_music_index = -1;
    g_music_paused = 1;
    SDL_UnlockAudioDevice(g_audio);

    for (i = 0; i < 300; i++) {
        play_music(i & 1);
        if ((i % 20) == 0) SDL_Delay(2);
    }

    SDL_LockAudioDevice(g_audio);
    CHECK(g_music.pcm && g_music.len > 0 && (g_music.len & 1u) == 0);
    CHECK(g_music.rate == g_audio_rate && g_music_index == 1);
    SDL_UnlockAudioDevice(g_audio);

    SDL_CloseAudioDevice(g_audio);
    g_audio = 0;
    g_audio_rate = 0;
    SDL_free(g_music.pcm);
    g_music.pcm = NULL;
    g_music.len = 0;
    g_music_pos = 0;
    SDL_Quit();
}

/* ----------------------------------------------------------- splash screens */

static void case_splash_frame_loop(void)
{
    CHECK(splash_frame_index(92, 0, 0) == 0);
    CHECK(splash_frame_index(92, 119, 0) == 0);
    CHECK(splash_frame_index(92, 120, 0) == 1);
    CHECK(splash_frame_index(92, 840, 0) == 7);
    CHECK(splash_frame_index(92, 960, 0) == 0);
    CHECK(splash_frame_index(87, 0, 2) == 2);
    CHECK(splash_frame_index(3, 0, 4) == 1);
    CHECK(splash_frame_index(0, 0, 0) == 0);
}

static void case_splash_viking_layout(void)
{
    LevelObject objects[] = {
        {100, 180, 32, 32, 2, 2095, 0}, /* Olaf, slot 2 */
        { 80, 140, 32, 32, 1, 2093, 0}, /* Baelog, slot 1 */
        { 60, 160, 32, 32, 0, 2087, 0}, /* Erik, slot 0 */
        {220,  30,  8,  8, 5,   21, 0}, /* non-Viking effect */
        {240,  30,  8,  8, 3, 2087, 0}  /* invalid slot */
    };
    LevelInfo li;
    SplashViking actors[VIKING_COUNT];

    memset(&li, 0, sizeof(li));
    li.objects = objects;
    li.object_count = (int)(sizeof(objects) / sizeof(objects[0]));

    memset(g_chars, 0, sizeof(g_chars));
    g_char_count = 3;
    snprintf(g_chars[0].name, sizeof(g_chars[0].name), "erik.lsp2");
    snprintf(g_chars[1].name, sizeof(g_chars[1].name), "baelog.lsp2");
    snprintf(g_chars[2].name, sizeof(g_chars[2].name), "olaf.lsp2");

    CHECK(splash_viking_layout(&li, actors) == VIKING_COUNT);
    CHECK(actors[0].strip == 0 && actors[0].x == 60 && actors[0].y == 160);
    CHECK(actors[1].strip == 1 && actors[1].x == 80 && actors[1].y == 140);
    CHECK(actors[2].strip == 2 && actors[2].x == 100 && actors[2].y == 180);
    CHECK(splash_viking_layout(NULL, actors) == 0);
    CHECK(splash_drop_offset(0, 3) == 264);
    CHECK(splash_drop_offset(450, 2) == 44);
    CHECK(splash_drop_offset(900, 2) == 0);
    CHECK(splash_landing_bounce(900, 2) == 0);
    CHECK(splash_landing_bounce(990, 2) == 16);
    CHECK(splash_landing_bounce(1080, 2) == 0);
}
/* ------------------------------------- real main loop: proximity/reload */

#define KEY_KIND 29, 32, 0

static int g_frame, g_sent, g_steps_done;

static int key_event(SDL_Event *ev, SDL_Keycode sym)
{
    memset(ev, 0, sizeof(*ev));
    ev->type = SDL_KEYDOWN;
    ev->key.keysym.sym = sym;
    return 1;
}

static int script(SDL_Event *ev)
{
    SDL_Keycode send = 0;
    if (!g_sent) {
        switch (g_frame) {
        case 0: send = SDLK_RETURN; break;          /* menu -> level a */
        case 1:                                     /* exactly 40 px away */
            CHECK(g_entity_count == 6 && g_near_box == -1);
            g_probe_texture = g_entity_sprites[21].texture;
            CHECK(g_probe_texture != NULL);
            g_probe_draws = 0;
            break;
        case 2:                                     /* 3 px dup, 4 px drawn */
            CHECK(g_probe_draws == 2);
            g_probe_texture = NULL;
            send = SDLK_e;
            break;
        case 3: CHECK(g_near_box == 1); send = SDLK_e; break;  /* 39 px */
        case 4: CHECK(g_near_box == 2); g_fail_create = 1;     /* nearest */
                send = SDLK_e; break;
        case 5:                                     /* failed reload */
            CHECK(g_entity_count == 0 && g_near_box == -1);
            g_fail_create = 0;
            send = SDLK_a;                          /* operate() is harmless */
            break;
        case 6: send = SDLK_e; break;               /* recovers on level b */
        case 7: CHECK(g_entity_count == 2 && g_near_box == 1);
                g_steps_done = 1; send = SDLK_ESCAPE; break;
        }
        if (g_frame > 8) { memset(ev, 0, sizeof(*ev)); ev->type = SDL_QUIT; g_sent = 1; return 1; }
        if (send) { g_sent = 1; return key_event(ev, send); }
    }
    g_sent = 0;
    g_frame++;
    return 0;
}

#define DIR_ROOT "sdmc:/switch/lost-vikings-2-nx/assets"

static void case_main_loop(void)
{
    /* Without character sheets the active viking stands with its center at
     * (136,170): key offsets below are relative to that point. */
    static const Obj a[] = {
        {0, 0, 8, 8, 0, 0, 0},       {176, 170, 8, 8, KEY_KIND},
        {160, 202, 8, 8, KEY_KIND},  {200, 60, 4, 4, 21, 0, 0},
        {203, 60, 4, 4, 21, 0, 0},   {204, 60, 4, 4, 21, 0, 0}};
    static const Obj b[] = {{0, 0, 8, 8, 0, 0, 0}, {175, 170, 8, 8, KEY_KIND}};
    static const Obj c[] = {
        {0, 0, 8, 8, 0, 0, 0},       {175, 170, 8, 8, KEY_KIND},
        {146, 170, 8, 8, KEY_KIND},  {106, 170, 8, 8, KEY_KIND}};
    static const char *manifest =
        "0\ta\t-\ta.lvm\t320\t320\n1\tb\t-\tb.lvm\t320\t320\n2\tc\t-\tc.lvm\t320\t320\n";
    static const char *entities = "21\tp.rgba\t4\t4\tother\thigh\n";
    Uint8 data[2048], sprite[64];
    char *argv[] = {(char *)"lv2", NULL};
    char tmp[] = "/tmp/lv2-runtime-XXXXXX";

    if (!mkdtemp(tmp) || chdir(tmp)) exit(2);
    mkdir("sdmc:", 0700); mkdir("sdmc:/switch", 0700);
    mkdir("sdmc:/switch/lost-vikings-2-nx", 0700);
    mkdir(DIR_ROOT, 0700); mkdir(DIR_ROOT "/entities", 0700);
    write_file(DIR_ROOT "/levels.txt", manifest, strlen(manifest));
    write_file(DIR_ROOT "/a.lvm", data, make_level(data, a, 6));
    write_file(DIR_ROOT "/b.lvm", data, make_level(data, b, 2));
    write_file(DIR_ROOT "/c.lvm", data, make_level(data, c, 4));
    write_file(DIR_ROOT "/entities/entities.txt", entities, strlen(entities));
    memset(sprite, 0xFF, sizeof(sprite));
    write_file(DIR_ROOT "/entities/p.rgba", sprite, sizeof(sprite));

    g_state = STATE_MENU;
    g_fly = 1; /* no gravity: the viking stays on its spawn object */
    g_script = script;
    CHECK(lv2_app_main(1, argv) == 0);
    CHECK(g_steps_done);
}

/* ----------------------------------------------------------------- run */

int main(void)
{
#define CASE(f) {#f, f}
    static const struct { const char *name; void (*fn)(void); } cases[] = {
        CASE(case_level_ok), CASE(case_level_create), CASE(case_level_update),
        CASE(case_level_img), CASE(case_level_attrs), CASE(case_level_objects),
        CASE(case_level_truncated), CASE(case_load_missing_file),
        CASE(case_audio_ok), CASE(case_audio_convert_fails),
        CASE(case_audio_alloc_fails), CASE(case_audio_bad_rate),
        CASE(case_audio_oversize), CASE(case_audio_stress),
        CASE(case_load_audio_passthrough), CASE(case_load_audio_convert_ok),
        CASE(case_load_audio_missing), CASE(case_load_audio_bad_rate),
        CASE(case_load_audio_convert_fails), CASE(case_load_audio_alloc_fails),
        CASE(case_load_audio_oversize), CASE(case_load_audio_odd_pcm),
        CASE(case_play_music_load_failure_preserves_track),
        CASE(case_play_music_swap_stress),
        CASE(case_splash_frame_loop), CASE(case_splash_viking_layout),
        CASE(case_main_loop)};
    int total = (int)(sizeof(cases) / sizeof(cases[0])), failed = 0, i;

    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    for (i = 0; i < total; i++) {
        int status = 0;
        pid_t pid;
        fflush(NULL);
        pid = fork();
        if (pid == 0) { cases[i].fn(); exit(g_failures ? 1 : 0); }
        if (pid < 0 || waitpid(pid, &status, 0) != pid) return 2;
        if (!WIFEXITED(status) || WEXITSTATUS(status)) {
            failed++;
            printf("FALHOU %s (status %d)\n", cases[i].name, status);
        } else {
            printf("ok     %s\n", cases[i].name);
        }
    }
    printf("runtime fault tests: %d/%d ok\n", total - failed, total);
    return failed ? 1 : 0;
}

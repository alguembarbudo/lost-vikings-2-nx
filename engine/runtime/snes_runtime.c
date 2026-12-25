/*
 * Hospedagem experimental do runtime SNESRecomp dentro do motor LV2.
 *
 * Reaproveita a janela/renderer SDL2 do motor e roda o jogo original
 * recompilado (mesma sequencia validada no artefato de investigacao):
 *   ROM do SD -> validacao de identidade -> RtlRegisterGame -> SnesInit
 *   -> frames reais -> apresentacao.
 *
 * Ativado apenas quando existe o arquivo-sinal no SD, para nao alterar o
 * comportamento normal do NRO.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>
#include <switch.h>

#include "common_cpu_infra.h"
#include "cpu.h"
#include "cpu_state.h"
#include "interp_bridge.h"
#include "joypad.h"
#include "ppu.h"
#include "rom_identity.h"
#include "snes.h"
#ifdef LV2_WITH_RUST_OVERLAY
#include "lv2_overlay.h"
#include "lv2_overlay_draw.h"
#endif

#define RT_ROM_PATH "sdmc:/switch/lost-vikings-2-nx/roms/LostVikings2.sfc"
#define RT_LOG_PATH "sdmc:/switch/lost-vikings-2-nx/snes_runtime.log"
/*
 * Widescreen SNES output is the default: 342x224 with 43 extra pixels
 * on each side. RT_SNES_NATIVE_256 was used by older build recipes and is
 * intentionally ignored so a stale define cannot silently disable widescreen.
 * Use RT_SNES_FORCE_NATIVE_256=1 only for an explicit native-mode diagnostic.
 */
#if defined(RT_SNES_FORCE_NATIVE_256) && RT_SNES_FORCE_NATIVE_256
#define RT_FRAME_W 256
#define RT_EXTRA_SPACE 0
#else
#define RT_FRAME_W 342
#define RT_EXTRA_SPACE 43
#endif
#ifndef RT_WIDESCREEN_LAYER_MASK
/* Diagnostic builds: 0x01=BG1, 0x02=BG2, 0x03=BG1+BG2. */
#define RT_WIDESCREEN_LAYER_MASK 0x03
#endif
/*
 * Detailed PPU register logging performs SD-card I/O whenever scroll state
 * changes. Keep it opt-in; enable with -DRT_PPU_TRACE=1 for short captures.
 */
#ifndef RT_PPU_TRACE
#define RT_PPU_TRACE 0
#endif
/*
 * With RT_PPU_TRACE=1, only video mode/layer-map changes are logged by
 * default. Add -DRT_PPU_TRACE_SCROLL=1 for scroll-change logging too; that
 * can produce one SD write per moving frame and is for short captures only.
 */
#ifndef RT_PPU_TRACE_SCROLL
#define RT_PPU_TRACE_SCROLL 0
#endif
/* Lightweight stage timing: one summary line per interval, not per frame. */
#ifndef RT_PERF_TRACE
#define RT_PERF_TRACE 1
#endif
#ifndef RT_PERF_INTERVAL
#define RT_PERF_INTERVAL 120
#endif
#if RT_PERF_INTERVAL < 1
#error RT_PERF_INTERVAL must be positive
#endif
#define RT_FRAME_H 224
#define RT_FRAME_PITCH (RT_FRAME_W * (int)sizeof(uint32_t))
#define RT_FRAME_BYTES (RT_FRAME_W * RT_FRAME_H * (int)sizeof(uint32_t))

extern const RtlGameInfo kGameInfo;
extern Ppu *g_ppu;

/* The allocation, SDL texture width, PPU pitch and upload pitch must agree. */
static uint32_t s_pixels[RT_FRAME_W * RT_FRAME_H];
static SDL_Texture *s_texture;
static SDL_AudioDeviceID s_audio_device;
static volatile unsigned g_audio_calls;
static volatile unsigned g_audio_nonzero;
static volatile unsigned g_audio_frames;
static volatile unsigned g_audio_peak;
#ifdef LV2_WITH_RUST_OVERLAY
static Lv2OverlayState s_overlay;
static volatile int s_overlay_audio_enabled = 1;
#endif

/* contrato de áudio do runtime */
void RtlRenderAudio(int16_t *audio_buffer, int samples, int channels);
void RtlSetAudioOutputRate(int freq);

static void sdl_audio_cb(void *userdata, Uint8 *stream, int len)
{
    int i;
    int16_t *s = (int16_t *)stream;
    int n = len / 2;
    uint32_t peak = 0;
    int callback_nonzero = 0;

    (void)userdata;
    RtlRenderAudio((int16_t *)stream, len / 4, 2); /* 4 bytes por amostra estereo */
#ifdef LV2_WITH_RUST_OVERLAY
    if (!s_overlay_audio_enabled) SDL_memset(stream, 0, (size_t)len);
#endif
    g_audio_calls++;
    g_audio_frames += (unsigned)(len / 4);
    for (i = 0; i < n; i++) {
        /* Promote before negation: abs(INT16_MIN) is 32768, not representable
         * in int16_t, so negating it in the narrow type is undefined. */
        int32_t sample = s[i];
        uint32_t magnitude = sample < 0 ? (uint32_t)-sample : (uint32_t)sample;
        if (magnitude > peak)
            peak = magnitude;
        if (sample)
            callback_nonzero = 1;
    }
    if (callback_nonzero)
        g_audio_nonzero++;
    if (peak > g_audio_peak)
        g_audio_peak = peak;
}

static void rt_log(const char *fmt, ...)
{
    FILE *f = fopen(RT_LOG_PATH, "a");
    va_list ap;

    if (!f)
        return;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void rt_destroy_texture(void)
{
    if (s_texture) {
        SDL_DestroyTexture(s_texture);
        s_texture = NULL;
    }
}

/*
 * PPU register trace for widescreen diagnosis. These are the live guest
 * register values exposed by Ppu; log only transitions to keep SD I/O low.
 * BGxSC raw bytes encode tilemap base (bits 2..7) and size (bits 0..1).
 */
#if RT_PPU_TRACE
static void rt_log_ppu_state(unsigned frame, const char *phase)
{
    static int initialized;
    static uint8_t last_mode, last_mosaic, last_setini, last_obsel;
    static uint8_t last_bgsc[4], last_main, last_sub;
    static uint16_t last_bgtiles;
#if RT_PPU_TRACE_SCROLL
    static uint16_t last_hscroll[4], last_vscroll[4];
#endif
    unsigned i;
    int changed = !initialized;

    if (!g_ppu)
        return;
    if (initialized) {
        changed = last_mode != g_ppu->bgmode ||
                  last_mosaic != g_ppu->mosaic ||
                  last_setini != g_ppu->setini ||
                  last_obsel != g_ppu->obsel ||
                  last_bgtiles != g_ppu->bgTileAdr ||
                  last_main != g_ppu->screenEnabled[0] ||
                  last_sub != g_ppu->screenEnabled[1];
        for (i = 0; i < 4; i++) {
            if (last_bgsc[i] != g_ppu->bgXsc[i]
#if RT_PPU_TRACE_SCROLL
                || last_hscroll[i] != g_ppu->hScroll[i]
                || last_vscroll[i] != g_ppu->vScroll[i]
#endif
               ) {
                changed = 1;
                break;
            }
        }
    }
    if (!changed)
        return;

    rt_log("ppu[%u/%s]: mode=%u mosaic=%02X setini=%02X obsel=%02X "
           "BG12/34NBA=%04X main=%02X sub=%02X "
           "BG1SC=%02X map=%04X %ux%u char=%04X scroll=%u,%u "
           "BG2SC=%02X map=%04X %ux%u char=%04X scroll=%u,%u "
           "BG3SC=%02X map=%04X %ux%u char=%04X scroll=%u,%u "
           "BG4SC=%02X map=%04X %ux%u char=%04X scroll=%u,%u "
           "ws(repeat=%02X mirror=%02X extra=%u/%u)",
           frame, phase, (unsigned)g_ppu->bgmode, (unsigned)g_ppu->mosaic,
           (unsigned)g_ppu->setini, (unsigned)g_ppu->obsel,
           (unsigned)g_ppu->bgTileAdr,
           (unsigned)g_ppu->screenEnabled[0],
           (unsigned)g_ppu->screenEnabled[1],
           (unsigned)g_ppu->bgXsc[0], (unsigned)(g_ppu->bgXsc[0] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[0] & 1),
           32u << ((g_ppu->bgXsc[0] >> 1) & 1),
           (unsigned)(((g_ppu->bgTileAdr >> (0 * 4)) & 0x0F) << 12),
           (unsigned)g_ppu->hScroll[0], (unsigned)g_ppu->vScroll[0],
           (unsigned)g_ppu->bgXsc[1], (unsigned)(g_ppu->bgXsc[1] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[1] & 1),
           32u << ((g_ppu->bgXsc[1] >> 1) & 1),
           (unsigned)(((g_ppu->bgTileAdr >> (1 * 4)) & 0x0F) << 12),
           (unsigned)g_ppu->hScroll[1], (unsigned)g_ppu->vScroll[1],
           (unsigned)g_ppu->bgXsc[2], (unsigned)(g_ppu->bgXsc[2] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[2] & 1),
           32u << ((g_ppu->bgXsc[2] >> 1) & 1),
           (unsigned)(((g_ppu->bgTileAdr >> (2 * 4)) & 0x0F) << 12),
           (unsigned)g_ppu->hScroll[2], (unsigned)g_ppu->vScroll[2],
           (unsigned)g_ppu->bgXsc[3], (unsigned)(g_ppu->bgXsc[3] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[3] & 1),
           32u << ((g_ppu->bgXsc[3] >> 1) & 1),
           (unsigned)(((g_ppu->bgTileAdr >> (3 * 4)) & 0x0F) << 12),
           (unsigned)g_ppu->hScroll[3], (unsigned)g_ppu->vScroll[3],
           (unsigned)g_ppu->wsLayerRepeat,
           (unsigned)g_ppu->wsLayerMirror,
           (unsigned)g_ppu->extraLeftCur,
           (unsigned)g_ppu->extraRightCur);

    initialized = 1;
    last_mode = g_ppu->bgmode;
    last_mosaic = g_ppu->mosaic;
    last_setini = g_ppu->setini;
    last_obsel = g_ppu->obsel;
    last_bgtiles = g_ppu->bgTileAdr;
    for (i = 0; i < 4; i++) {
        last_bgsc[i] = g_ppu->bgXsc[i];
#if RT_PPU_TRACE_SCROLL
        last_hscroll[i] = g_ppu->hScroll[i];
        last_vscroll[i] = g_ppu->vScroll[i];
#endif
    }
    last_main = g_ppu->screenEnabled[0];
    last_sub = g_ppu->screenEnabled[1];
}

#endif /* RT_PPU_TRACE */

int snes_runtime_requested(void)
{
    FILE *f = fopen("sdmc:/switch/lost-vikings-2-nx/snes_runtime.flag", "r");

    if (!f)
        return 0;
    fclose(f);
    return 1;
}

/* Roda o runtime ate a janela fechar. Retorna 0 em sucesso. */
int snes_runtime_run(SDL_Renderer *renderer)
{
    FILE *f;
    long size;
    unsigned char *buf;
    SnesRomFacts facts;
    char explain[256];
    int verdict;
    Snes *snes;
    unsigned frames = 0;
#if RT_PERF_TRACE
    Uint64 perf_freq = SDL_GetPerformanceFrequency();
    Uint64 perf_run_ticks = 0;
    Uint64 perf_ppu_trace_ticks = 0;
    Uint64 perf_draw_ticks = 0;
    Uint64 perf_present_ticks = 0;
    Uint64 perf_total_ticks = 0;
    InterpExecutionShare perf_share_prev;
    int perf_share_prev_valid = 0;
    long perf_tier_hits_prev = 0;
#endif

    g_audio_calls = 0;
    g_audio_nonzero = 0;
    g_audio_frames = 0;
    g_audio_peak = 0;
    remove(RT_LOG_PATH);
    rt_log("entrou: runtime solicitado");
    rt_log("video: modo %s, framebuffer=%dx%d pitch=%d bytes buffer=%d bytes extra=%d/side",
#ifdef RT_SNES_NATIVE_256
           "nativo",
#else
           "widescreen",
#endif
           RT_FRAME_W, RT_FRAME_H, RT_FRAME_PITCH, RT_FRAME_BYTES,
           RT_EXTRA_SPACE);
    rt_log("widescreen: BG layer mask=0x%02X (compile-time selectable)",
           (unsigned)RT_WIDESCREEN_LAYER_MASK);
    rt_log("telemetry: ppu_trace=%d ppu_trace_scroll=%d perf_trace=%d interval=%d",
           RT_PPU_TRACE, RT_PPU_TRACE_SCROLL, RT_PERF_TRACE, RT_PERF_INTERVAL);
    s_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING, RT_FRAME_W, RT_FRAME_H);
    if (!s_texture) {
        rt_log("video: falha ao criar textura: %s", SDL_GetError());
        return 1;
    }

    f = fopen(RT_ROM_PATH, "rb");
    if (!f) {
        rt_log("ROM encontrada: NAO (%s)", RT_ROM_PATH);
        rt_destroy_texture();
        return 1;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) <= 0 ||
        size > 8L * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) {
        rt_log("ROM encontrada: tamanho invalido");
        fclose(f);
        rt_destroy_texture();
        return 1;
    }
    buf = (unsigned char *)malloc((size_t)size);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        rt_log("ROM encontrada: falha de leitura");
        free(buf);
        fclose(f);
        rt_destroy_texture();
        return 1;
    }
    fclose(f);
    rt_log("ROM encontrada: %ld bytes", size);

    memset(&facts, 0, sizeof(facts));
    explain[0] = '\0';
    verdict = snes_rom_identity_check_image(buf, (size_t)size, NULL, 0, NULL,
                                           "Lost Vikings 2", NULL, &facts,
                                           explain, sizeof(explain));
    if (verdict != kSnesRom_Ok) {
        rt_log("identidade validada: NAO (verdict %d) %s", verdict, explain);
        free(buf);
        rt_destroy_texture();
        return 1;
    }
    rt_log("identidade validada: crc32=%s", facts.crc32_hex);

    RtlRegisterGame(&kGameInfo);
    rt_log("RtlRegisterGame: ok");

    snes = SnesInit(buf, (int)size);
    if (!snes) {
        rt_log("SnesInit: falhou");
        free(buf);
        rt_destroy_texture();
        return 1;
    }
    rt_log("SnesInit: ok");
    /* O buffer da ROM fica vivo: o runtime aponta para ele (g_rom). */

    joypad_set_connected(0, 1);
    joypad_set_connected(1, 1);

#ifdef LV2_WITH_RUST_OVERLAY
    /* Initialize mute state before the audio callback can start. */
    lv2_overlay_init(&s_overlay);
    s_overlay_audio_enabled = lv2_overlay_audio_enabled(&s_overlay);
#endif

    {
        SDL_AudioSpec want, have;
        SDL_zero(want);
        want.freq = 32000; /* host target; audio bridge resamples from native 32040 Hz */
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 1024;
        want.callback = sdl_audio_cb;
        rt_log("audio startup: antes SDL_OpenAudioDevice");
        s_audio_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (s_audio_device) {
            rt_log("audio startup: SDL_OpenAudioDevice ok (device=%u freq=%d channels=%d)",
                   (unsigned)s_audio_device, have.freq, have.channels);
            rt_log("audio startup: antes RtlSetAudioOutputRate");
            RtlSetAudioOutputRate(have.freq);
            rt_log("audio startup: RtlSetAudioOutputRate ok");
            rt_log("audio startup: antes SDL_PauseAudioDevice");
            SDL_PauseAudioDevice(s_audio_device, 0);
            rt_log("audio startup: SDL_PauseAudioDevice ok");
            rt_log("audio: %d Hz %d canais", have.freq, have.channels);
        } else {
            rt_log("audio startup: SDL_OpenAudioDevice falhou (%s)", SDL_GetError());
            rt_log("audio: falha (%s)", SDL_GetError());
        }
    }


#if RT_PERF_TRACE
    InterpExecutionShareGet(&perf_share_prev);
    perf_share_prev_valid = 1;
    perf_tier_hits_prev = interp_tier_hit_count();
#endif

    SDL_Joystick *joy = SDL_JoystickOpen(0);
#ifdef LV2_WITH_RUST_OVERLAY
    uint16_t previous_mask = 0;
#endif
    rt_log("joystick: %s", joy ? SDL_JoystickName(joy) : "nenhum");

    for (;;) {
        SDL_Event ev;
        int quit = 0;
        uint16_t mask = 0;
#if RT_PERF_TRACE
        Uint64 perf_frame_start = SDL_GetPerformanceCounter();
        Uint64 perf_stage_start = 0;
#endif

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT)
                quit = 1;
        }
        if (quit)
            break;
        if (joy) {
            if (SDL_JoystickGetButton(joy, 0)) mask |= 0x0100;  /* A */
            if (SDL_JoystickGetButton(joy, 1)) mask |= 0x0001;  /* B */
            if (SDL_JoystickGetButton(joy, 2)) mask |= 0x0200;  /* X */
            if (SDL_JoystickGetButton(joy, 3)) mask |= 0x0002;  /* Y */
            if (SDL_JoystickGetButton(joy, 10)) mask |= 0x0008; /* Start */
            if (SDL_JoystickGetButton(joy, 11)) mask |= 0x0004; /* Select */
            if (SDL_JoystickGetButton(joy, 6)) mask |= 0x0400;  /* L */
            if (SDL_JoystickGetButton(joy, 7)) mask |= 0x0800;  /* R */
            if (SDL_JoystickGetButton(joy, 12)) mask |= 0x0040; /* esquerda */
            if (SDL_JoystickGetButton(joy, 13)) mask |= 0x0010; /* cima */
            if (SDL_JoystickGetButton(joy, 14)) mask |= 0x0080; /* direita */
            if (SDL_JoystickGetButton(joy, 15)) mask |= 0x0020; /* baixo */
        }
#ifdef LV2_WITH_RUST_OVERLAY
        {
            int overlay_was_open = lv2_overlay_is_open(&s_overlay);
            uint16_t pressed = (uint16_t)(mask & (uint16_t)~previous_mask);
            uint32_t buttons = 0;
            uint8_t action;
            if (pressed & 0x0010) buttons |= LV2_OVL_UP;
            if (pressed & 0x0020) buttons |= LV2_OVL_DOWN;
            if (pressed & 0x0100) buttons |= LV2_OVL_CONFIRM;
            if (pressed & 0x0001) buttons |= LV2_OVL_CANCEL;
            if (pressed & 0x0008) buttons |= LV2_OVL_START;
            if (buttons) (void)lv2_overlay_input(&s_overlay, buttons);
            action = lv2_overlay_take_action(&s_overlay);
            if (action == LV2_OVL_TOGGLE_AUDIO) {
                int enabled = lv2_overlay_audio_enabled(&s_overlay);
                if (s_audio_device) SDL_LockAudioDevice(s_audio_device);
                s_overlay_audio_enabled = enabled;
                if (s_audio_device) SDL_UnlockAudioDevice(s_audio_device);
            }
            previous_mask = mask;
            if (overlay_was_open || lv2_overlay_is_open(&s_overlay)) mask = 0;
        }
#endif
        joypad_set_pad(0, mask);
        g_snes->input1_currentState = mask; /* campo autoritativo do latch */
#ifdef LV2_WITH_RUST_OVERLAY
        if (!lv2_overlay_is_open(&s_overlay)) {
#endif
        PpuBeginDrawing(g_ppu, (uint8_t *)s_pixels, (size_t)RT_FRAME_PITCH, 1);
        PpuSetExtraSpace(g_ppu, RT_EXTRA_SPACE);
        /*
         * Expansao natural do mundo: nao repetir nem espelhar a linha nativa.
         * A mascara e selecionavel em build para isolar a camada que gera
         * pixels invalidos nas margens:
         *   0x01 = BG1; 0x02 = BG2; 0x03 = BG1 + BG2.
         * BG3/BG4 permanecem fora da expansao por padrao.
         */
        if (RT_EXTRA_SPACE > 0)
            PpuSetWidescreenLayerMask(g_ppu, RT_WIDESCREEN_LAYER_MASK);
#if RT_PERF_TRACE
        perf_stage_start = SDL_GetPerformanceCounter();
#endif
        kGameInfo.run_frame();
#if RT_PERF_TRACE
        perf_run_ticks += SDL_GetPerformanceCounter() - perf_stage_start;
#endif

        /*
         * The captured cemetery scene uses two 8x8 Mode-1 world planes:
         * BG1 map $1800 and BG2 map $1000, each 64x32 tiles (512x256 px).
         * Keep synthetic widescreen margins inside those authored horizontal
         * bounds. Use each plane's own PPU scroll phase; native x=[0,256)
         * and genuine in-room edge art remain untouched by WorldClipBand.
         *
         * Gate this policy on the observed map layout instead of applying a
         * guessed 512px world to unrelated rooms, title screens or HUD maps.
         * Re-apply after run_frame because the world policy is frame-local.
         */
        if (RT_EXTRA_SPACE > 0 &&
            PPU_mode(g_ppu) == 1 &&
            !PPU_bigTiles(g_ppu, 0) &&
            !PPU_bigTiles(g_ppu, 1) &&
            PPU_bgTilemapAdr(g_ppu, 0) == 0x1800 &&
            PPU_bgTilemapAdr(g_ppu, 1) == 0x1000 &&
            PPU_bgTilemapWider(g_ppu, 0) &&
            PPU_bgTilemapWider(g_ppu, 1) &&
            !PPU_bgTilemapHigher(g_ppu, 0) &&
            !PPU_bgTilemapHigher(g_ppu, 1)) {
            if (RT_WIDESCREEN_LAYER_MASK & 0x01)
                PpuSetWidescreenLayerWorldClipBand(
                    g_ppu, 0, 0, RT_FRAME_H, 0, 0, 512);
            if (RT_WIDESCREEN_LAYER_MASK & 0x02)
                PpuSetWidescreenLayerWorldClipBand(
                    g_ppu, 1, 0, RT_FRAME_H, 1, 0, 512);
        }

#if RT_PPU_TRACE
#if RT_PERF_TRACE
        perf_stage_start = SDL_GetPerformanceCounter();
#endif
        rt_log_ppu_state(frames, "after");
#if RT_PERF_TRACE
        perf_ppu_trace_ticks += SDL_GetPerformanceCounter() - perf_stage_start;
#endif
#endif
#if RT_PERF_TRACE
        perf_stage_start = SDL_GetPerformanceCounter();
#endif
        kGameInfo.draw_ppu_frame();
#if RT_PERF_TRACE
        perf_draw_ticks += SDL_GetPerformanceCounter() - perf_stage_start;
#endif
#ifdef LV2_WITH_RUST_OVERLAY
        }
#endif
#if RT_PERF_TRACE
        perf_stage_start = SDL_GetPerformanceCounter();
#endif
        SDL_UpdateTexture(s_texture, NULL, s_pixels, RT_FRAME_PITCH);
        SDL_RenderClear(renderer);
        {
            /* Preserva a proporcao: letterbox em vez de esticar a textura. */
            int ww = 0, wh = 0;
            SDL_Rect dst;
            double aspect = (double)RT_FRAME_W / (double)RT_FRAME_H;

            SDL_GetRendererOutputSize(renderer, &ww, &wh);
            if (ww > 0 && wh > 0) {
                if ((double)ww / aspect <= (double)wh) {
                    dst.w = ww;
                    dst.h = (int)((double)ww / aspect);
                } else {
                    dst.h = wh;
                    dst.w = (int)((double)wh * aspect);
                }
                dst.x = (ww - dst.w) / 2;
                dst.y = (wh - dst.h) / 2;
                SDL_RenderCopy(renderer, s_texture, NULL, &dst);
            }
        }
#ifdef LV2_WITH_RUST_OVERLAY
        lv2_overlay_draw(renderer, &s_overlay);
#endif
        SDL_RenderPresent(renderer);
#if RT_PERF_TRACE
        perf_present_ticks += SDL_GetPerformanceCounter() - perf_stage_start;
        perf_total_ticks += SDL_GetPerformanceCounter() - perf_frame_start;
#endif
        frames++;
        if (frames % RT_PERF_INTERVAL == 0) {
#if RT_PERF_TRACE
            if (perf_freq > 0 && perf_total_ticks > 0) {
                const double interval = (double)RT_PERF_INTERVAL;
                rt_log("perf[%u]: run_frame=%.2fms ppu_trace=%.2fms draw_ppu=%.2fms "
                       "present=%.2fms loop=%.2fms fps=%.1f",
                       frames,
                       (double)perf_run_ticks * 1000.0 / (double)perf_freq / interval,
                       (double)perf_ppu_trace_ticks * 1000.0 / (double)perf_freq / interval,
                       (double)perf_draw_ticks * 1000.0 / (double)perf_freq / interval,
                       (double)perf_present_ticks * 1000.0 / (double)perf_freq / interval,
                       (double)perf_total_ticks * 1000.0 / (double)perf_freq / interval,
                       interval * (double)perf_freq / (double)perf_total_ticks);
            }
            {
                InterpExecutionShare current;
                InterpExecutionShareGet(&current);
                if (perf_share_prev_valid) {
                    uint64_t interp_delta = current.interp_cycles >= perf_share_prev.interp_cycles
                        ? current.interp_cycles - perf_share_prev.interp_cycles : current.interp_cycles;
                    uint64_t aot_delta = current.native_cycles >= perf_share_prev.native_cycles
                        ? current.native_cycles - perf_share_prev.native_cycles : current.native_cycles;
                    uint64_t idle_delta = current.scpu_replayed_cycles >= perf_share_prev.scpu_replayed_cycles
                        ? current.scpu_replayed_cycles - perf_share_prev.scpu_replayed_cycles
                        : current.scpu_replayed_cycles;
                    uint64_t total_delta = interp_delta + aot_delta + idle_delta;
                    long tier_hits = interp_tier_hit_count();
                    long tier_delta = tier_hits >= perf_tier_hits_prev
                        ? tier_hits - perf_tier_hits_prev : tier_hits;
                    double interp_pct = total_delta
                        ? 100.0 * (double)interp_delta / (double)total_delta : 0.0;
                    double aot_pct = total_delta
                        ? 100.0 * (double)aot_delta / (double)total_delta : 0.0;
                    double idle_pct = total_delta
                        ? 100.0 * (double)idle_delta / (double)total_delta : 0.0;
                    rt_log("guest[%u]: interp=%.1f%% aot=%.1f%% idle=%.1f%% "
                           "interp_insns=+%llu tier_downs=+%ld sa1_interp_cycles=+%llu",
                           frames, interp_pct, aot_pct, idle_pct,
                           (unsigned long long)(current.interp_insns >= perf_share_prev.interp_insns
                               ? current.interp_insns - perf_share_prev.interp_insns
                               : current.interp_insns),
                           tier_delta,
                           (unsigned long long)(current.sa1_interp_cycles >= perf_share_prev.sa1_interp_cycles
                               ? current.sa1_interp_cycles - perf_share_prev.sa1_interp_cycles
                               : current.sa1_interp_cycles));
                    perf_tier_hits_prev = tier_hits;
                }
                perf_share_prev = current;
                perf_share_prev_valid = 1;
            }
            perf_run_ticks = 0;
            perf_ppu_trace_ticks = 0;
            perf_draw_ticks = 0;
            perf_present_ticks = 0;
            perf_total_ticks = 0;
#endif
            char stats[192];
            unsigned audio_calls, audio_nonzero, audio_frames, audio_peak;
            extern int RtlAudioDeliveryStatsJson(char *out, size_t capacity);
            /* SDL_LockAudioDevice serializes this snapshot with the callback. */
            if (s_audio_device) SDL_LockAudioDevice(s_audio_device);
            audio_calls = g_audio_calls;
            audio_nonzero = g_audio_nonzero;
            audio_frames = g_audio_frames;
            audio_peak = g_audio_peak;
            if (s_audio_device) SDL_UnlockAudioDevice(s_audio_device);
            stats[0] = '\0';
            RtlAudioDeliveryStatsJson(stats, sizeof(stats));
            rt_log("quadro %u apresentado | audio: calls=%u nao-silenciosas=%u frames=%u pico=%u | %s",
                   frames, audio_calls, audio_nonzero, audio_frames, audio_peak, stats);
        }
    }
    /* Stop the callback before returning to the host runtime. */
    if (s_audio_device) {
        SDL_CloseAudioDevice(s_audio_device);
        s_audio_device = 0;
    }
    if (joy) SDL_JoystickClose(joy);
    rt_destroy_texture();
    rt_log("fim: %u quadros", frames);
    return 0;
}

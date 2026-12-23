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

#define RT_ROM_PATH "sdmc:/switch/lost-vikings-2-nx/roms/LostVikings2.sfc"
#define RT_LOG_PATH "sdmc:/switch/lost-vikings-2-nx/snes_runtime.log"
/*
 * Widescreen SNES output follows SNESRecomp's native wide-frame geometry:
 * 256 * 4/3, rounded to an even width = 342 pixels (43 extra per side).
 * Build with -DRT_SNES_NATIVE_256=1 to retain the original 256x224 mode.
 */
#ifdef RT_SNES_NATIVE_256
#define RT_FRAME_W 256
#define RT_EXTRA_SPACE 0
#else
#define RT_FRAME_W 342
#define RT_EXTRA_SPACE 43
#endif
#define RT_FRAME_H 224
#define RT_FRAME_PITCH (RT_FRAME_W * (int)sizeof(uint32_t))
#define RT_FRAME_BYTES (RT_FRAME_W * RT_FRAME_H * (int)sizeof(uint32_t))

extern const RtlGameInfo kGameInfo;
extern Ppu *g_ppu;

/* The allocation, SDL texture width, PPU pitch and upload pitch must agree. */
static uint32_t s_pixels[RT_FRAME_W * RT_FRAME_H];
static SDL_Texture *s_texture;
static volatile unsigned g_audio_calls;
static volatile unsigned g_audio_nonzero;
static volatile unsigned g_audio_frames;
static volatile unsigned g_audio_peak;

/* contrato de áudio do runtime */
void RtlRenderAudio(int16_t *audio_buffer, int samples, int channels);
void RtlSetAudioOutputRate(int freq);

static void sdl_audio_cb(void *userdata, Uint8 *stream, int len)
{
    int i;
    int16_t *s = (int16_t *)stream;
    int n = len / 2;
    int16_t peak = 0;

    (void)userdata;
    RtlRenderAudio((int16_t *)stream, len / 4, 2); /* 4 bytes por amostra estereo */
    g_audio_calls++;
    g_audio_frames += (unsigned)(len / 4);
    for (i = 0; i < n; i++) {
        int16_t v = s[i] < 0 ? (int16_t)-s[i] : s[i];
        if (v > peak)
            peak = v;
        if (s[i]) {
            g_audio_nonzero++;
            break;
        }
    }
    if ((unsigned)peak > g_audio_peak)
        g_audio_peak = (unsigned)peak;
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

/*
 * PPU register trace for widescreen diagnosis. These are the live guest
 * register values exposed by Ppu; log only transitions to keep SD I/O low.
 * BGxSC raw bytes encode tilemap base (bits 2..7) and size (bits 0..1).
 */
static void rt_log_ppu_state(unsigned frame, const char *phase)
{
    static int initialized;
    static uint8_t last_mode, last_mosaic, last_setini, last_obsel;
    static uint8_t last_bgsc[4], last_main[4], last_sub[4];
    static uint16_t last_bgtiles, last_hscroll[4], last_vscroll[4];
    unsigned i;
    int changed = !initialized;

    if (!g_ppu)
        return;
    if (initialized) {
        changed = last_mode != g_ppu->bgmode ||
                  last_mosaic != g_ppu->mosaic ||
                  last_setini != g_ppu->setini ||
                  last_obsel != g_ppu->obsel ||
                  last_bgtiles != g_ppu->bgTileAdr;
        for (i = 0; i < 4; i++) {
            if (last_bgsc[i] != g_ppu->bgXsc[i] ||
                last_hscroll[i] != g_ppu->hScroll[i] ||
                last_vscroll[i] != g_ppu->vScroll[i] ||
                last_main[i] != g_ppu->screenEnabled[0] ||
                last_sub[i] != g_ppu->screenEnabled[1]) {
                changed = 1;
                break;
            }
        }
    }
    if (!changed)
        return;

    rt_log("ppu[%u/%s]: mode=%u mosaic=%02X setini=%02X obsel=%02X "
           "BG12NBA=%04X main=%02X sub=%02X "
           "BG1SC=%02X map=%04X %ux%u scroll=%u,%u "
           "BG2SC=%02X map=%04X %ux%u scroll=%u,%u "
           "BG3SC=%02X map=%04X %ux%u scroll=%u,%u "
           "BG4SC=%02X map=%04X %ux%u scroll=%u,%u "
           "ws(repeat=%02X mirror=%02X extra=%u/%u)",
           frame, phase, g_ppu->bgmode, g_ppu->mosaic, g_ppu->setini,
           g_ppu->obsel, g_ppu->bgTileAdr,
           g_ppu->screenEnabled[0], g_ppu->screenEnabled[1],
           g_ppu->bgXsc[0], (unsigned)(g_ppu->bgXsc[0] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[0] & 1),
           32u << ((g_ppu->bgXsc[0] >> 1) & 1),
           g_ppu->hScroll[0], g_ppu->vScroll[0],
           g_ppu->bgXsc[1], (unsigned)(g_ppu->bgXsc[1] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[1] & 1),
           32u << ((g_ppu->bgXsc[1] >> 1) & 1),
           g_ppu->hScroll[1], g_ppu->vScroll[1],
           g_ppu->bgXsc[2], (unsigned)(g_ppu->bgXsc[2] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[2] & 1),
           32u << ((g_ppu->bgXsc[2] >> 1) & 1),
           g_ppu->hScroll[2], g_ppu->vScroll[2],
           g_ppu->bgXsc[3], (unsigned)(g_ppu->bgXsc[3] & 0xFC) << 8,
           32u << (g_ppu->bgXsc[3] & 1),
           32u << ((g_ppu->bgXsc[3] >> 1) & 1),
           g_ppu->hScroll[3], g_ppu->vScroll[3],
           g_ppu->wsLayerRepeat, g_ppu->wsLayerMirror,
           g_ppu->extraLeftCur, g_ppu->extraRightCur);

    initialized = 1;
    last_mode = g_ppu->bgmode;
    last_mosaic = g_ppu->mosaic;
    last_setini = g_ppu->setini;
    last_obsel = g_ppu->obsel;
    last_bgtiles = g_ppu->bgTileAdr;
    for (i = 0; i < 4; i++) {
        last_bgsc[i] = g_ppu->bgXsc[i];
        last_hscroll[i] = g_ppu->hScroll[i];
        last_vscroll[i] = g_ppu->vScroll[i];
    }
    for (i = 0; i < 4; i++) {
        last_main[i] = g_ppu->screenEnabled[0];
        last_sub[i] = g_ppu->screenEnabled[1];
    }
}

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

    rt_log("entrou: runtime solicitado");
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
    s_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING, RT_FRAME_W, RT_FRAME_H);
    if (!s_texture) {
        rt_log("video: falha ao criar textura: %s", SDL_GetError());
        return 1;
    }

    f = fopen(RT_ROM_PATH, "rb");
    if (!f) {
        rt_log("ROM encontrada: NAO (%s)", RT_ROM_PATH);
        return 1;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) <= 0 ||
        size > 8L * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) {
        rt_log("ROM encontrada: tamanho invalido");
        fclose(f);
        return 1;
    }
    buf = (unsigned char *)malloc((size_t)size);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        rt_log("ROM encontrada: falha de leitura");
        free(buf);
        fclose(f);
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
        return 1;
    }
    rt_log("identidade validada: crc32=%s", facts.crc32_hex);

    RtlRegisterGame(&kGameInfo);
    rt_log("RtlRegisterGame: ok");

    snes = SnesInit(buf, (int)size);
    if (!snes) {
        rt_log("SnesInit: falhou");
        free(buf);
        return 1;
    }
    rt_log("SnesInit: ok");
    /* O buffer da ROM fica vivo: o runtime aponta para ele (g_rom). */

    joypad_set_connected(0, 1);
    joypad_set_connected(1, 1);

    {
        SDL_AudioSpec want, have;
        SDL_zero(want);
        want.freq = 32000; /* taxa nativa do S-DSP: evita reamostragem */
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 1024;
        want.callback = sdl_audio_cb;
        SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (dev) {
            RtlSetAudioOutputRate(have.freq);
            SDL_PauseAudioDevice(dev, 0);
            rt_log("audio: %d Hz %d canais", have.freq, have.channels);
        } else {
            rt_log("audio: falha (%s)", SDL_GetError());
        }
    }

    SDL_Joystick *joy = SDL_JoystickOpen(0);
    rt_log("joystick: %s", joy ? SDL_JoystickName(joy) : "nenhum");

    for (;;) {
        SDL_Event ev;
        int quit = 0;
        uint16_t mask = 0;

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
        joypad_set_pad(0, mask);
        if (frames >= 200 && frames < 216) {
            joypad_set_pad(0, 0x0008); /* diagnostico: START injetado */
            mask = 0x0008;
        }
        g_snes->input1_currentState = mask; /* campo autoritativo do latch */
        rt_log_ppu_state(frames, "before");
        PpuBeginDrawing(g_ppu, (uint8_t *)s_pixels, (size_t)RT_FRAME_PITCH, 1);
        PpuSetExtraSpace(g_ppu, RT_EXTRA_SPACE);
        /* Politicas de margem SEMPRE depois de ExtraSpace (ele as reinicializa),
         * reaplicadas a cada quadro. Teste B: Repeat somente em BG2. */
        if (RT_EXTRA_SPACE > 0) {
            g_ppu->wsLayerMirror = 0x00;
            g_ppu->wsLayerRepeat = 0x02;
        }
        kGameInfo.run_frame();
        rt_log_ppu_state(frames, "after");
        if (frames == 212) {
            unsigned b, word = 0;
            unsigned antes = joypad_get_pad(0);
            joypad_write_strobe(g_snes, 1);
            joypad_write_strobe(g_snes, 0);
            for (b = 0; b < 16; b++)
                word |= (unsigned)joypad_read_port(g_snes, 0) << b;
            rt_log("diag: antes=%04X serial=%04X depois=%04X 4218=%02X 4219=%02X",
                   antes, word, joypad_get_pad(0),
                   (unsigned)joypad_auto_read_reg_addr(g_snes, 0x4218),
                   (unsigned)joypad_auto_read_reg_addr(g_snes, 0x4219));
        }
        kGameInfo.draw_ppu_frame();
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
        SDL_RenderPresent(renderer);
        frames++;
        if (frames % 120 == 0) {
            char stats[192];
            extern int RtlAudioDeliveryStatsJson(char *out, size_t capacity);
            stats[0] = '\0';
            RtlAudioDeliveryStatsJson(stats, sizeof(stats));
            rt_log("quadro %u apresentado | audio: calls=%u nao-silenciosas=%u frames=%u pico=%u | %s",
                   frames, g_audio_calls, g_audio_nonzero, g_audio_frames, g_audio_peak, stats);
        }
    }
    rt_log("fim: %u quadros", frames);
    return 0;
}

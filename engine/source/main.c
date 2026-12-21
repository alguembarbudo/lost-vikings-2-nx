/*
 * The Lost Vikings 2 - Nintendo Switch port
 * Engine skeleton: SDL2 + libnx.
 *
 * Opens a 1280x720 window, animates a simple scene, plays a short tone
 * through the Switch audio output and exits with (+).
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <switch.h>
#include <SDL.h>

#define SCREEN_W 1280
#define SCREEN_H 720

static SDL_AudioDeviceID audio_dev = 0;
static SDL_AudioSpec audio_spec;

static void open_audio(void)
{
    SDL_AudioSpec want;

    SDL_zero(want);
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 2048;

    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &audio_spec, 0);
    if (!audio_dev) {
        SDL_Log("SDL_OpenAudioDevice: %s", SDL_GetError());
        return;
    }
    SDL_PauseAudioDevice(audio_dev, 0);
}

static void queue_tone(double freq, double seconds)
{
    int rate, n, i;
    Sint16 *buf;

    if (!audio_dev)
        return;
    rate = audio_spec.freq;
    n = (int)(rate * seconds);
    buf = SDL_malloc((size_t)n * sizeof(Sint16));
    if (!buf)
        return;
    for (i = 0; i < n; i++) {
        double env = 1.0 - (double)i / (double)n; /* fade out */
        buf[i] = (Sint16)(7000.0 * env * sin(2.0 * M_PI * freq * (double)i / rate));
    }
    SDL_QueueAudio(audio_dev, buf, (Uint32)n * sizeof(Sint16));
    SDL_free(buf);
}

int main(int argc, char *argv[])
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Event event;
    Uint32 start;
    int done = 0;

    (void)argc;
    (void)argv;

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

    /* railed joycons are mapped to joystick #0 */
    if (SDL_JoystickOpen(0) == NULL)
        SDL_Log("SDL_JoystickOpen: %s", SDL_GetError());

    open_audio();
    queue_tone(880.0, 0.5);

    start = SDL_GetTicks();
    while (!done) {
        double t;
        int i;
        static const Uint8 colors[3][3] = {
            {214, 60, 60},  /* Erik  */
            {60, 190, 90},  /* Baleog */
            {70, 120, 220}, /* Olaf  */
        };

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_QUIT:
                done = 1;
                break;
            case SDL_JOYBUTTONDOWN:
                if (event.jbutton.which != 0)
                    break;
                if (event.jbutton.button == 10) /* (+) */
                    done = 1;
                else if (event.jbutton.button == 0) /* (A) */
                    queue_tone(440.0 + 110.0 * (SDL_GetTicks() / 500 % 4), 0.25);
                break;
            default:
                break;
            }
        }

        t = (SDL_GetTicks() - start) / 1000.0;
        SDL_SetRenderDrawColor(renderer, 12, 8, 20, 255);
        SDL_RenderClear(renderer);
        for (i = 0; i < 3; i++) {
            double ph = t * 1.7 + i * 2.1;
            SDL_Rect r;
            r.x = (int)(SCREEN_W / 2 + (SCREEN_W / 3) * sin(ph)) - 60;
            r.y = (int)(SCREEN_H / 2 + (SCREEN_H / 3) * cos(ph * 1.3)) - 60;
            r.w = 120;
            r.h = 120;
            SDL_SetRenderDrawColor(renderer, colors[i][0], colors[i][1], colors[i][2], 255);
            SDL_RenderFillRect(renderer, &r);
        }
        SDL_RenderPresent(renderer);
    }

    SDL_CloseAudioDevice(audio_dev);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

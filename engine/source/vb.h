/*
 * The Lost Vikings 2 - Nintendo Switch port
 * Beam Software VBV1 movie decoder (SIFF container).
 *
 * Porta do decodificador validado em Python (tools/dos_audio.py), que por
 * sua vez segue o vb.c do FFmpeg. Só lê o arquivo; nada é gravado.
 */

#ifndef LV2_VB_H
#define LV2_VB_H

#include <SDL.h>

typedef struct {
    Uint16 flags;
    int gmc_x, gmc_y;
    Uint32 video_off, video_len;
    Uint32 palette_off, palette_len;
    Uint16 duration;
} VbBlock;

typedef struct {
    Uint8 *data;
    size_t size;
    Uint16 width, height, rate;
    Uint8 audio_bits, audio_flags;
    VbBlock *blocks;
    int block_count;
    int next_block;
    Uint8 *frame;
    Uint8 *prev;
    Uint8 palette[768];
    Uint8 *audio;
    size_t audio_size;
} VbMovie;

int vb_open(VbMovie *movie, const char *path);
void vb_close(VbMovie *movie);
/* decodifica o próximo quadro; retorna a duração em ms (0 = fim) */
int vb_next_frame(VbMovie *movie);
/* converte o quadro atual para ARGB8888 */
void vb_frame_argb(const VbMovie *movie, Uint32 *out);

#endif

/*
 * The Lost Vikings 2 - Nintendo Switch port
 * Beam Software VBV1 movie decoder (SIFF container).
 */

#include <stdlib.h>
#include <string.h>

#include "vb.h"

static Uint16 rd16(const Uint8 *p)
{
    return (Uint16)(p[0] | (p[1] << 8));
}

static Uint32 rd32(const Uint8 *p)
{
    return (Uint32)p[0] | ((Uint32)p[1] << 8) | ((Uint32)p[2] << 16) | ((Uint32)p[3] << 24);
}

static Uint32 rd32be(const Uint8 *p)
{
    return ((Uint32)p[0] << 24) | ((Uint32)p[1] << 16) | ((Uint32)p[2] << 8) | (Uint32)p[3];
}

static const Uint16 VB_PATTERNS[64] = {
    0x0660, 0xFF00, 0xCCCC, 0xF000, 0x8888, 0x000F, 0x1111, 0xFEC8,
    0x8CEF, 0x137F, 0xF731, 0xC800, 0x008C, 0x0013, 0x3100, 0xCC00,
    0x00CC, 0x0033, 0x3300, 0x0FF0, 0x6666, 0x00F0, 0x0F00, 0x2222,
    0x4444, 0xF600, 0x8CC8, 0x006F, 0x1331, 0x318C, 0xC813, 0x33CC,
    0x6600, 0x0CC0, 0x0066, 0x0330, 0xF900, 0xC88C, 0x009F, 0x3113,
    0x6000, 0x0880, 0x0006, 0x0110, 0xCC88, 0xFC00, 0x00CF, 0x88CC,
    0x003F, 0x1133, 0x3311, 0xF300, 0x6FF6, 0x0603, 0x08C6, 0x8C63,
    0xC631, 0x6310, 0xC060, 0x0136, 0x136C, 0x36C8, 0x6C80, 0x324C
};

static void apply_palette(VbMovie *movie, const Uint8 *p, Uint32 len)
{
    int start, count, k;

    if (len < 2)
        return;
    start = p[0];
    count = ((p[1] - 1) & 0xFF) + 1;
    for (k = 0; k < count; k++) {
        int i = start + k;
        if (i > 255 || 5 + 3 * k >= (int)len)
            break;
        movie->palette[i * 3] = p[2 + 3 * k];
        movie->palette[i * 3 + 1] = p[3 + 3 * k];
        movie->palette[i * 3 + 2] = p[4 + 3 * k];
    }
}

/* blocos 4x4 sobre o quadro anterior (vb_decode_framedata do FFmpeg) */
static int decode_framedata(VbMovie *movie, const Uint8 *fd, int fd_len, int offset)
{
    const int width = movie->width;
    const int height = movie->height;
    const int pend = width * height;
    Uint8 *prev = movie->prev;
    Uint8 *cur = movie->frame;
    int blocks = (width >> 2) * (height >> 2);
    int g = 0, blk, blk2 = 0, blocktypes = 0;
    int prevpos = offset, curpos = 0;

    for (blk = 0; blk < blocks; blk++) {
        int y, x;
        if (!(blk & 3)) {
            if (g >= fd_len)
                return 0;
            blocktypes = fd[g++];
        }
        switch (blocktypes & 0xC0) {
        case 0x00: /* copia do quadro anterior */
            for (y = 0; y < 4; y++) {
                int src = prevpos + y * width;
                if (src >= 0 && src + 4 <= pend)
                    memcpy(cur + curpos + y * width, prev + src, 4);
                else
                    memset(cur + curpos + y * width, 0, 4);
            }
            break;
        case 0x40: {
            int t;
            if (g >= fd_len)
                return 0;
            t = fd[g++];
            if (t == 0) { /* bloco cru */
                for (y = 0; y < 4; y++) {
                    if (g + 4 > fd_len)
                        return 0;
                    memcpy(cur + curpos + y * width, fd + g, 4);
                    g += 4;
                }
            } else { /* compensação de movimento */
                int dx = ((t & 0xF) ^ 8) - 8;
                int dy = ((t >> 4) ^ 8) - 8;
                int delta = dx + dy * width;
                for (y = 0; y < 4; y++) {
                    int src = prevpos + delta + y * width;
                    if (src >= 0 && src + 4 <= pend)
                        memcpy(cur + curpos + y * width, prev + src, 4);
                    else
                        memset(cur + curpos + y * width, 0, 4);
                }
            }
            break;
        }
        case 0x80: /* preenche */
            if (g >= fd_len)
                return 0;
            for (y = 0; y < 4; y++)
                memset(cur + curpos + y * width, fd[g], 4);
            g++;
            break;
        default: { /* padrão */
            int t, pattype;
            Uint16 pattern;
            if (g >= fd_len)
                return 0;
            t = fd[g++];
            pattype = t >> 6;
            pattern = VB_PATTERNS[t & 0x3F];
            if (pattype == 0) {
                Uint8 a, b;
                if (g + 2 > fd_len)
                    return 0;
                a = fd[g];
                b = fd[g + 1];
                g += 2;
                for (y = 0; y < 4; y++)
                    for (x = 0; x < 4; x++, pattern >>= 1)
                        cur[curpos + x + y * width] = (pattern & 1) ? b : a;
            } else if (pattype == 1 || pattype == 2) {
                Uint8 a;
                if (pattype == 1)
                    pattern = (Uint16)~pattern;
                if (g >= fd_len)
                    return 0;
                a = fd[g++];
                for (y = 0; y < 4; y++)
                    for (x = 0; x < 4; x++, pattern >>= 1) {
                        int src = prevpos + x + y * width;
                        if ((pattern & 1) && src >= 0 && src < pend)
                            cur[curpos + x + y * width] = prev[src];
                        else
                            cur[curpos + x + y * width] = a;
                    }
            } else {
                return 0;
            }
            break;
        }
        }
        blocktypes = (blocktypes << 2) & 0xFF;
        curpos += 4;
        prevpos += 4;
        blk2++;
        if (blk2 == (width >> 2)) {
            blk2 = 0;
            curpos += width * 3;
            prevpos += width * 3;
        }
    }
    return 1;
}

int vb_open(VbMovie *movie, const char *path)
{
    size_t size = 0;
    Uint8 *data;
    Uint32 body_size;
    size_t pos, end;
    int capacity = 64;
    size_t audio_cap = 0;

    memset(movie, 0, sizeof(*movie));
    data = (Uint8 *)SDL_LoadFile(path, &size);
    if (!data)
        return 0;
    if (size < 0x3C || memcmp(data, "SIFF", 4) != 0 || memcmp(data + 8, "VBV1", 4) != 0 ||
        memcmp(data + 12, "VBHD", 4) != 0 || memcmp(data + 0x34, "BODY", 4) != 0) {
        SDL_free(data);
        return 0;
    }
    movie->data = data;
    movie->size = size;
    movie->width = rd16(data + 0x16);
    movie->height = rd16(data + 0x18);
    movie->audio_bits = data[0x1C];
    movie->audio_flags = data[0x1D];
    movie->rate = rd16(data + 0x1E);
    body_size = rd32be(data + 0x38);
    if (0x3C + body_size > size) {
        vb_close(movie);
        return 0;
    }
    movie->blocks = SDL_malloc(sizeof(VbBlock) * capacity);
    if (!movie->blocks) {
        vb_close(movie);
        return 0;
    }
    pos = 0x3C;
    end = 0x3C + body_size;
    while (pos + 6 <= end) {
        Uint32 bsize = rd32(data + pos);
        Uint16 flags = rd16(data + pos + 4);
        size_t p = pos + 6;
        size_t bend = pos + bsize;
        VbBlock *block;

        if (bsize < 6 || bend > end)
            break;
        if (movie->block_count == capacity) {
            VbBlock *grown;
            capacity *= 2;
            grown = SDL_realloc(movie->blocks, sizeof(VbBlock) * capacity);
            if (!grown)
                break;
            movie->blocks = grown;
        }
        block = &movie->blocks[movie->block_count++];
        memset(block, 0, sizeof(*block));
        block->flags = flags;
        if (flags & 1) {
            block->gmc_x = (Sint16)rd16(data + p);
            block->gmc_y = (Sint16)rd16(data + p + 2);
            p += 4;
        }
        if (flags & 4) { /* áudio */
            Uint32 sz = rd32(data + p);
            size_t len = sz - 4;
            if (sz < 4 || p + sz > bend) {
                vb_close(movie);
                return 0;
            }
            if (movie->audio_size + len > audio_cap) {
                size_t new_cap = (audio_cap ? audio_cap * 2 : 65536);
                Uint8 *grown;
                while (new_cap < movie->audio_size + len)
                    new_cap *= 2;
                grown = SDL_realloc(movie->audio, new_cap);
                if (!grown) {
                    vb_close(movie);
                    return 0;
                }
                movie->audio = grown;
                audio_cap = new_cap;
            }
            memcpy(movie->audio + movie->audio_size, data + p + 4, len);
            movie->audio_size += len;
            p += sz;
        }
        if (flags & 8) { /* vídeo */
            Uint32 sz = rd32(data + p);
            if (sz < 4 || p + sz > bend) {
                vb_close(movie);
                return 0;
            }
            block->video_off = (Uint32)(p + 4);
            block->video_len = sz - 4;
            p += sz;
        }
        if (flags & 16) { /* paleta */
            Uint32 sz = rd32(data + p);
            if (sz < 4 || p + sz > bend) {
                vb_close(movie);
                return 0;
            }
            block->palette_off = (Uint32)(p + 4);
            block->palette_len = sz - 4;
            p += sz;
        }
        if (flags & 32) { /* duração */
            block->duration = rd16(data + p);
            p += 2;
        }
        if (p != bend) {
            vb_close(movie);
            return 0;
        }
        pos = bend;
    }
    movie->frame = SDL_calloc(1, (size_t)movie->width * movie->height);
    movie->prev = SDL_calloc(1, (size_t)movie->width * movie->height);
    if (!movie->frame || !movie->prev) {
        vb_close(movie);
        return 0;
    }
    return 1;
}

void vb_close(VbMovie *movie)
{
    SDL_free(movie->blocks);
    SDL_free(movie->frame);
    SDL_free(movie->prev);
    SDL_free(movie->audio);
    SDL_free(movie->data);
    memset(movie, 0, sizeof(*movie));
}

int vb_next_frame(VbMovie *movie)
{
    while (movie->next_block < movie->block_count) {
        VbBlock *block = &movie->blocks[movie->next_block++];
        int has_video = block->video_len > 0;

        if (has_video) {
            int offset = block->gmc_x + block->gmc_y * movie->width;
            if (!decode_framedata(movie, movie->data + block->video_off,
                                  (int)block->video_len, offset))
                return 0;
            memcpy(movie->prev, movie->frame, (size_t)movie->width * movie->height);
        }
        if (block->palette_len)
            apply_palette(movie, movie->data + block->palette_off, block->palette_len);
        if (has_video)
            return block->duration;
    }
    return 0;
}

void vb_frame_argb(const VbMovie *movie, Uint32 *out)
{
    int i;
    int n = movie->width * movie->height;

    for (i = 0; i < n; i++) {
        int c = movie->frame[i];
        out[i] = 0xFF000000u | ((Uint32)movie->palette[c * 3] << 16) |
                 ((Uint32)movie->palette[c * 3 + 1] << 8) | movie->palette[c * 3 + 2];
    }
}

#include <SDL.h>
#include "lv2_overlay.h"

static const unsigned char *glyph(char c)
{
    static const unsigned char g[37][5] = {
        {0x7e,0x11,0x11,0x11,0x7e}, {0x7f,0x49,0x49,0x49,0x36},
        {0x3e,0x41,0x41,0x41,0x22}, {0x7f,0x41,0x41,0x22,0x1c},
        {0x7f,0x49,0x49,0x49,0x41}, {0x7f,0x09,0x09,0x09,0x01},
        {0x3e,0x41,0x49,0x49,0x7a}, {0x7f,0x08,0x08,0x08,0x7f},
        {0x00,0x41,0x7f,0x41,0x00}, {0x20,0x40,0x41,0x3f,0x01},
        {0x7f,0x08,0x14,0x22,0x41}, {0x7f,0x40,0x40,0x40,0x40},
        {0x7f,0x02,0x0c,0x02,0x7f}, {0x7f,0x04,0x08,0x10,0x7f},
        {0x3e,0x41,0x41,0x41,0x3e}, {0x7f,0x09,0x09,0x09,0x06},
        {0x3e,0x41,0x51,0x21,0x5e}, {0x7f,0x09,0x19,0x29,0x46},
        {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7f,0x01,0x01},
        {0x3f,0x40,0x40,0x40,0x3f}, {0x1f,0x20,0x40,0x20,0x1f},
        {0x3f,0x40,0x38,0x40,0x3f}, {0x63,0x14,0x08,0x14,0x63},
        {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43},
        {0x3e,0x51,0x49,0x45,0x3e}, {0x00,0x42,0x7f,0x40,0x00},
        {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4b,0x31},
        {0x18,0x14,0x12,0x7f,0x10}, {0x27,0x45,0x45,0x45,0x39},
        {0x3c,0x4a,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
        {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1e},
        {0,0,0,0,0}
    };
    if (c >= 'A' && c <= 'Z') return g[c-'A'];
    if (c >= '0' && c <= '9') return g[26+c-'0'];
    return g[36];
}

static void draw_text(SDL_Renderer *r, int x, int y, const char *s, int scale,
                      Uint8 cr, Uint8 cg, Uint8 cb, Uint8 ca)
{
    SDL_Rect px;
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    for (; *s; ++s, x += 6*scale) {
        const unsigned char *bits = glyph(*s);
        int col, row;
        for (col=0; col<5; ++col) for (row=0; row<7; ++row) {
            if (bits[col] & (1u << row)) {
                px.x=x+col*scale; px.y=y+row*scale;
                px.w=scale; px.h=scale;
                SDL_RenderFillRect(r,&px);
            }
        }
    }
}

void lv2_overlay_draw(SDL_Renderer *r, const Lv2OverlayState *s)
{
    int w=0,h=0,i, panel_w, panel_h, x,y,scale;
    SDL_Rect rect;
    static const char *items[3] = {"CONTINUAR","MUSICA","WIDESCREEN"};
    char label[24];
    if (!r || !s || !s->open) return;
    SDL_GetRendererOutputSize(r,&w,&h);
    if (w<=0 || h<=0) return;
    scale = h >= 700 ? 3 : 2;
    panel_w = w*58/100; if(panel_w>560) panel_w=560;
    panel_h = 238*scale/2;
    x=(w-panel_w)/2; y=(h-panel_h)/2;

    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,0,0,150);
    rect.x=0;rect.y=0;rect.w=w;rect.h=h;SDL_RenderFillRect(r,&rect);

    SDL_SetRenderDrawColor(r,12,12,14,245);
    rect.x=x;rect.y=y;rect.w=panel_w;rect.h=panel_h;SDL_RenderFillRect(r,&rect);
    SDL_SetRenderDrawColor(r,105,86,53,255);
    SDL_RenderDrawRect(r,&rect);
    rect.x=x+5;rect.y=y+5;rect.w=panel_w-10;rect.h=panel_h-10;
    SDL_SetRenderDrawColor(r,65,54,38,255);SDL_RenderDrawRect(r,&rect);

    draw_text(r,x+24,y+20,"THE LOST VIKINGS 2",scale,238,202,126,255);
    SDL_SetRenderDrawColor(r,112,91,56,255);
    SDL_RenderDrawLine(r,x+20,y+20+10*scale,x+panel_w-20,y+20+10*scale);

    for(i=0;i<3;i++) {
        int iy=y+48*scale/2+i*42*scale/2;
        if(i==s->selected) {
            SDL_SetRenderDrawColor(r,78,59,31,235);
            rect.x=x+14;rect.y=iy-7;rect.w=panel_w-28;rect.h=32*scale/2;
            SDL_RenderFillRect(r,&rect);
            draw_text(r,x+25,iy," >",scale,255,218,137,255);
        }
        if(i==0) {
            draw_text(r,x+25+(i==s->selected?0:0),iy,items[i],scale,
                      i==s->selected?255:205,i==s->selected?218:198,
                      i==s->selected?137:177,255);
        } else if(i==1) {
            SDL_snprintf(label,sizeof(label),"MUSICA %s",s->music_enabled?"LIGADA":"DESLIGADA");
            draw_text(r,x+25,iy,label,scale, i==s->selected?255:205, i==s->selected?218:198, i==s->selected?137:177,255);
        } else {
            SDL_snprintf(label,sizeof(label),"WIDESCREEN %s",s->widescreen_enabled?"LIGADO":"DESLIGADO");
            draw_text(r,x+25,iy,label,scale, i==s->selected?255:205, i==s->selected?218:198, i==s->selected?137:177,255);
        }
    }
    draw_text(r,x+22,y+panel_h-25,"D PAD NAVEGAR   A SELECIONAR   B VOLTAR",1,155,145,126,255);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
}

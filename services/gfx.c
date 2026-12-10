/*
 * gfx.c -- vedi gfx.h.
 * Livello: Services (logica pura).
 */
#include "gfx.h"
#include "font5x7.h"
#include <string.h>

/* Stessa organizzazione della RAM dell'SSD1306: [pagina][colonna], bit 0 = riga alta */
static uint8_t s_fb[GFX_PAGES][GFX_WIDTH];
static uint8_t s_sent[GFX_PAGES][GFX_WIDTH];   /* copia di cio' che il display mostra */
static uint8_t s_scan;                          /* da dove riprendere la ricerca (round-robin) */

void gfx_init(void)
{
    memset(s_fb, 0, sizeof s_fb);
    memset(s_sent, 0xFF, sizeof s_sent);        /* diverso da tutto: al primo giro si invia tutto */
    s_scan = 0u;
}

void gfx_clear(void)
{
    memset(s_fb, 0, sizeof s_fb);
}

void gfx_set_pixel(int x, int y, bool on)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return;                                  /* clipping: niente scritture fuori array */
    }
    uint8_t mask = (uint8_t)(1u << (y % 8));
    if (on) s_fb[y / 8][x] |= mask;
    else    s_fb[y / 8][x] &= (uint8_t)~mask;
}

bool gfx_get_pixel(int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return false;
    }
    return (s_fb[y / 8][x] & (1u << (y % 8))) != 0u;
}

int gfx_text(int x, int y, const char *text)
{
    for (; text != 0 && *text != '\0'; text++) {
        const uint8_t *glyph = font5x7_glyph(*text);
        for (int col = 0; col < (int)FONT5X7_WIDTH; col++) {
            for (int row = 0; row < (int)FONT5X7_HEIGHT; row++) {
                gfx_set_pixel(x + col, y + row, (glyph[col] >> row) & 1u);
            }
        }
        x += (int)GFX_CHAR_W;
    }
    return x;
}

void gfx_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            gfx_set_pixel(xx, yy, on);
        }
    }
}

void gfx_rect(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    gfx_fill_rect(x, y, w, 1, true);
    gfx_fill_rect(x, y + h - 1, w, 1, true);
    gfx_fill_rect(x, y, 1, h, true);
    gfx_fill_rect(x + w - 1, y, 1, h, true);
}

void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max)
{
    gfx_rect(x, y, w, h);
    if (max == 0u || w <= 4 || h <= 4) return;
    if (value > max) value = max;
    int inner = w - 4;
    int filled = (int)(((uint32_t)inner * value + max / 2u) / max);
    gfx_fill_rect(x + 2, y + 2, filled, h - 4, true);
}

bool gfx_next_changed_page(uint8_t *page, const uint8_t **data)
{
    for (uint8_t n = 0; n < GFX_PAGES; n++) {
        uint8_t p = (uint8_t)((s_scan + n) % GFX_PAGES);
        if (memcmp(s_fb[p], s_sent[p], GFX_WIDTH) != 0) {
            memcpy(s_sent[p], s_fb[p], GFX_WIDTH);
            s_scan = (uint8_t)((p + 1u) % GFX_PAGES);
            *page = p;
            *data = s_sent[p];                   /* copia stabile: il chiamante puo' inviarla */
            return true;
        }
    }
    return false;
}

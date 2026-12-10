/*
 * gfx.c -- implementazione di gfx.h.
 * Livello: Services (logica pura).
 */
#include <string.h>
#include "gfx.h"
#include "font5x7.h"

/* 8 x 128 = 1 KB di RAM: allocazione statica, niente malloc (guida par. 2.2) */
static uint8_t framebuffer[GFX_PAGES][GFX_WIDTH];

/* PASSO 23: copia di cio' che il display sta mostrando (altro KB di RAM) */
static uint8_t sent[GFX_PAGES][GFX_WIDTH];
static uint8_t next_scan;               /* da dove riprendere la ricerca (giro circolare) */
static bool    sent_valid;              /* false = "sent" non affidabile: inviare tutto */

void gfx_clear(void)
{
    memset(framebuffer, 0, sizeof framebuffer);
}

void gfx_set_pixel(int x, int y, bool on)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return;                          /* clipping: niente scritture fuori dall'array */
    }
    uint8_t mask = (uint8_t)(1u << (y % 8));
    if (on) framebuffer[y / 8][x] |= mask;
    else    framebuffer[y / 8][x] &= (uint8_t)~mask;
}

bool gfx_get_pixel(int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return false;
    }
    return (framebuffer[y / 8][x] & (1u << (y % 8))) != 0u;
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
    if (w <= 0 || h <= 0) {
        return;
    }
    gfx_fill_rect(x, y, w, 1, true);
    gfx_fill_rect(x, y + h - 1, w, 1, true);
    gfx_fill_rect(x, y, 1, h, true);
    gfx_fill_rect(x + w - 1, y, 1, h, true);
}

void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max)
{
    gfx_rect(x, y, w, h);
    if (max == 0u || w <= 4 || h <= 4) {
        return;
    }
    if (value > max) {
        value = max;
    }
    int inner  = w - 4;                  /* 1 px di bordo + 1 px di spazio per lato */
    int filled = (int)(((uint32_t)inner * value + max / 2u) / max);   /* arrotondato */
    gfx_fill_rect(x + 2, y + 2, filled, h - 4, true);
}

const uint8_t *gfx_get_page(uint8_t page)
{
    return (page < GFX_PAGES) ? framebuffer[page] : 0;
}

bool gfx_next_changed_page(uint8_t *page, const uint8_t **data)
{
    for (uint8_t n = 0; n < GFX_PAGES; n++) {
        uint8_t p = (uint8_t)((next_scan + n) % GFX_PAGES);
        if (!sent_valid || memcmp(framebuffer[p], sent[p], GFX_WIDTH) != 0) {
            memcpy(sent[p], framebuffer[p], GFX_WIDTH);
            next_scan = (uint8_t)((p + 1u) % GFX_PAGES);
            if (p == GFX_PAGES - 1u) {
                sent_valid = true;      /* completato un giro intero: ora "sent" e' affidabile */
            }
            *page = p;
            *data = sent[p];            /* copia stabile: resta valida anche se si ridisegna */
            return true;
        }
    }
    sent_valid = true;
    return false;
}

void gfx_invalidate(void)
{
    sent_valid = false;
    next_scan  = 0u;
}

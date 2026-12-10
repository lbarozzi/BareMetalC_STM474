/*
 * gfx.c -- implementazione di gfx.h.
 * Livello: Services (logica pura).
 */
#include <string.h>
#include "gfx.h"
#include "font5x7.h"

/* 8 x 128 = 1 KB di RAM: allocazione statica, niente malloc (guida par. 2.2) */
static uint8_t framebuffer[GFX_PAGES][GFX_WIDTH];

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

const uint8_t *gfx_get_page(uint8_t page)
{
    return (page < GFX_PAGES) ? framebuffer[page] : 0;
}

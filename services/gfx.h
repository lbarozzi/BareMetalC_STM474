/*
 * gfx.h -- grafica minima su framebuffer monocromatico 128x64.
 * Livello: Services (logica pura: nessun hardware, testabile su PC).
 *
 * Si disegna in RAM; poi chi possiede il display (app/ui) chiede con
 * gfx_next_changed_page() quali pagine sono cambiate e le invia al driver.
 * Cosi' il display riceve solo le pagine modificate.
 */
#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#define GFX_WIDTH        128u
#define GFX_HEIGHT        64u
#define GFX_PAGES        (GFX_HEIGHT / 8u)
#define GFX_CHAR_W         6u   /**< 5 pixel + 1 di spazio */
#define GFX_LINE_H         8u

/** Azzera framebuffer e copia "gia' inviata": tutte le pagine risulteranno cambiate. */
void gfx_init(void);

/** Cancella il framebuffer (non il display). */
void gfx_clear(void);

void gfx_set_pixel(int x, int y, bool on);
bool gfx_get_pixel(int x, int y);

/** Scrive testo con font 5x7; (x, y) = angolo in alto a sinistra. Ritorna la x finale. */
int gfx_text(int x, int y, const char *text);

/** Rettangolo pieno o solo bordo. Le parti fuori schermo vengono tagliate. */
void gfx_fill_rect(int x, int y, int w, int h, bool on);
void gfx_rect(int x, int y, int w, int h);

/** Barra orizzontale: bordo + riempimento proporzionale a value/max. */
void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max);

/**
 * Cerca una pagina diversa da quella inviata l'ultima volta. Se la trova:
 * la segna come inviata, mette il numero in *page e il puntatore ai 128 byte
 * in *data e ritorna true. Una pagina per chiamata: non blocca il super-loop.
 */
bool gfx_next_changed_page(uint8_t *page, const uint8_t **data);

#endif /* GFX_H */

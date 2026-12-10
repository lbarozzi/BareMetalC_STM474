/*
 * gfx.h -- grafica minima su framebuffer monocromatico 128x64.
 * Livello: Services (guida par. 7): logica pura, nessun hardware, testabile sul PC.
 *
 * PASSO 21: si disegna in RAM (framebuffer); poi chi possiede il display
 * prende le pagine con gfx_get_page() e le manda al driver SH1106.
 * Il framebuffer ha la stessa organizzazione della RAM del display:
 * [pagina][colonna], ogni byte = 8 pixel in verticale (bit 0 = in alto).
 * PASSO 22: rettangoli e barra proporzionale.
 * PASSO 23: copia di cio' che il display mostra gia'; gfx_next_changed_page()
 *   restituisce solo le pagine cambiate, una alla volta.
 */
#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#define GFX_WIDTH    128u
#define GFX_HEIGHT    64u
#define GFX_PAGES    (GFX_HEIGHT / 8u)
#define GFX_CHAR_W     6u   /**< 5 pixel + 1 di spazio */
#define GFX_LINE_H     8u

/** Cancella il framebuffer (non il display). */
void gfx_clear(void);

/** Accende/spegne un pixel. Fuori dallo schermo: ignorato (clipping). */
void gfx_set_pixel(int x, int y, bool on);
bool gfx_get_pixel(int x, int y);

/** Scrive testo con font 5x7; (x, y) = angolo in alto a sinistra. Ritorna la x finale. */
int gfx_text(int x, int y, const char *text);

/** Rettangolo pieno (on = acceso/spento) o solo bordo. Le parti fuori schermo vengono tagliate. */
void gfx_fill_rect(int x, int y, int w, int h, bool on);
void gfx_rect(int x, int y, int w, int h);

/** Barra orizzontale: bordo + riempimento proporzionale a value/max. */
void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max);

/** I 128 byte della pagina `page` (0..7), pronti per sh1106_write_page(). */
const uint8_t *gfx_get_page(uint8_t page);

/**
 * PASSO 23: cerca una pagina diversa da quella inviata l'ultima volta. Se la trova:
 * la segna come inviata, mette il numero in *page e il puntatore ai 128 byte
 * in *data e ritorna true. Una pagina per chiamata: non blocca il super-loop.
 */
bool gfx_next_changed_page(uint8_t *page, const uint8_t **data);

/** PASSO 23: considera tutte le pagine "da inviare" (es. display appena ricollegato). */
void gfx_invalidate(void);

#endif /* GFX_H */

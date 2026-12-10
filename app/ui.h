/*
 * ui.h -- interfaccia operatore sul display OLED.
 * Livello: Application (guida par. 6).
 *
 * PASSO 22: ogni UI_REFRESH_MS ridisegna la schermata nel framebuffer e la
 * invia TUTTA al display (8 pagine). Sullo schermo compare anche "UI MAX":
 * il tempo massimo trascorso dentro ui_step(), cioe' quanto il super-loop
 * resta bloccato dalla UI. Guardatelo: al passo 23 lo faremo crollare.
 *
 * Il display NON e' indispensabile: se manca, il LED continua a lampeggiare
 * (separare il non critico dal critico: guida par. 18.2).
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

#define UI_REFRESH_MS  200u    /**< ridisegno della schermata (5 volte al secondo) */

/** Cio' di cui la UI ha bisogno dal mondo esterno (stessa idea di BlinkAppIo). */
typedef struct {
    HalStatus (*write_page)(uint8_t page, const uint8_t *data);   /**< invia 128 byte al display */
    uint32_t  (*get_ms)(void);                                     /**< millisecondi dal boot */
} UiIo;

/** display_ok: esito di sh1106_init() eseguita in main. HAL_ERR_PARAM se manca un puntatore. */
HalStatus ui_init(const UiIo *io, bool display_ok);

/** Da chiamare a ogni giro del super-loop. */
void ui_step(void);

#endif /* UI_H */

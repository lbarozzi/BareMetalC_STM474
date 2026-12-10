/*
 * ui.h -- interfaccia operatore sul display OLED.
 * Livello: Application.
 *
 * Il display NON e' indispensabile: se manca o si guasta il LED continua
 * a lampeggiare e la UI riprova a collegarsi ogni UI_RETRY_MS.
 * (Separare il non critico dal critico: guida par. 18.2.)
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

#define UI_REFRESH_MS   200u    /**< ridisegno della schermata (5 volte al secondo) */
#define UI_RETRY_MS    2000u    /**< senza display: nuovo tentativo ogni 2 s */

/** display_ok: esito di ssd1306_driver_init() eseguita in main. */
void ui_init(uint32_t now_ms, bool display_ok);

/** Da chiamare a ogni giro del super-loop: al massimo UNA pagina inviata per chiamata. */
void ui_tick(uint32_t now_ms);

bool ui_display_available(void);

#endif /* UI_H */

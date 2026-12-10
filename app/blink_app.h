/*
 * blink_app.h -- logica applicativa: il LED lampeggia alla velocita'
 * impostata dal potenziometro.
 * Livello: Application.
 *
 * Non bloccante [NO-09]: blink_app_tick() fa un pezzetto di lavoro e
 * ritorna subito; il super-loop la chiama ogni millisecondo.
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdint.h>

/** Inizializza la logica (i driver devono essere gia' inizializzati). */
void blink_app_init(uint32_t now_ms);

/**
 * Da chiamare a ogni giro del super-loop.
 * Il tempo arriva come parametro: cosi' nei test lo decidiamo noi.
 */
void blink_app_tick(uint32_t now_ms);

/** Intervallo di lampeggio attuale (ms tra due commutazioni del LED). */
uint32_t blink_app_get_interval_ms(void);

#endif /* BLINK_APP_H */

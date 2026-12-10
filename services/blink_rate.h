/*
 * blink_rate.h -- converte la posizione del potenziometro nell'intervallo di lampeggio.
 * Livello: Services.
 *
 * Logica pura: niente hardware, niente HAL. Si testa su PC (passo 5).
 * Sostituisce la "formula magica" valore/2+150 [NO-02] e aggiunge il filtro [NO-10].
 */
#ifndef BLINK_RATE_H
#define BLINK_RATE_H

#include <stdint.h>

/** Parametri del servizio: struct con campi nominati (guida par. 21.3). */
typedef struct {
    uint16_t raw_max;          /**< fondo scala della lettura grezza (es. 4095) */
    uint32_t min_interval_ms;  /**< intervallo con potenziometro a 0 */
    uint32_t max_interval_ms;  /**< intervallo con potenziometro a fondo scala */
    uint32_t deadband_ms;      /**< variazioni piu' piccole vengono ignorate (anti-jitter) */
} BlinkRateConfig;

/** Numero di campioni della media mobile (potenza di 2). */
#define BLINK_RATE_FILTER_LEN  8u

/** Inizializza (o reinizializza) il servizio. cfg non deve essere NULL. */
void blink_rate_init(const BlinkRateConfig *cfg);

/**
 * Aggiunge una lettura grezza, aggiorna il filtro e restituisce
 * l'intervallo corrente in ms (sempre tra min e max).
 */
uint32_t blink_rate_update(uint16_t raw);

/** Ultimo intervallo calcolato, senza aggiungere campioni. */
uint32_t blink_rate_get_interval_ms(void);

/** Ultima media filtrata (utile per il display). */
uint16_t blink_rate_get_filtered_raw(void);

#endif /* BLINK_RATE_H */

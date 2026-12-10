/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c.
 * PASSO 13: i puntatori a funzione sono raccolti in una struct (vtable,
 *   guida par. 13.1) passata dall'esterno. blink_app.c non include piu'
 *   nessun driver: usa solo quello che riceve. Chi la chiama decide se
 *   dietro ci sono i driver veri (main.c) o dei finti (test, passo 14).
 * PASSO 17: il pulsante B1 mette in pausa / fa ripartire il lampeggio.
 * PASSO 18: comportamento descritto da una macchina a stati (guida par. 23-25):
 *
 *            BUTTON                      SENSOR_FAIL
 *   RUNNING <------> PAUSED    RUNNING ------------> FAULT
 *                              PAUSED  ------------> FAULT
 *                              FAULT --BUTTON [sensore ok]--> RUNNING
 *
 *   LED: RUNNING = periodo dal potenziometro, PAUSED = spento, FAULT = 50 ms.
 * PASSO 22: funzioni di lettura per la UI (sola lettura: la UI non comanda nulla).
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Stati dell'applicazione (enum tipizzato: visibile per nome nel debugger, guida par. 34.2) */
typedef enum {
    APP_STATE_RUNNING = 0,
    APP_STATE_PAUSED,
    APP_STATE_FAULT,
} AppState;

/** Cio' di cui l'applicazione ha bisogno dal mondo esterno. */
typedef struct {
    HalStatus (*read_pot)(uint16_t *out_value);   /**< posizione del potenziometro 0..4095 */
    HalStatus (*set_led)(bool on);                /**< accende/spegne il LED */
    uint32_t  (*get_ms)(void);                    /**< millisecondi dal boot */
    HalStatus (*read_button)(bool *out_pressed);  /**< PASSO 17: B1 premuto adesso? (grezzo) */
} BlinkAppIo;

/** Inizializza lo stato. `io` deve restare valida per tutta la vita del programma.
    HAL_ERR_PARAM se manca un puntatore. */
HalStatus blink_app_init(const BlinkAppIo *io);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

/** Stato corrente (per i test e per il display). */
AppState blink_app_get_state(void);

/** Nome dello stato da mostrare: "RUN", "PAUSA", "GUASTO". */
const char *blink_app_state_name(AppState s);

/** Ultimo valore filtrato del potenziometro (0..4095). */
uint16_t blink_app_get_pot_value(void);

/** Periodo di lampeggio attuale in ms. */
uint32_t blink_app_get_period_ms(void);

#endif /* BLINK_APP_H */

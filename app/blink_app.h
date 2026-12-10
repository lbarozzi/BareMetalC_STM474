/*
 * blink_app.h -- logica applicativa: il LED lampeggia alla velocita'
 * impostata dal potenziometro; il pulsante B1 mette in pausa.
 * Livello: Application.
 *
 * Non bloccante [NO-09]: blink_app_tick() fa un pezzetto di lavoro e
 * ritorna subito; il super-loop la chiama ogni millisecondo.
 *
 * Macchina a stati (guida par. 23-25):
 *
 *   Stato    | Evento        | Nuovo stato | Azione
 *   ---------+---------------+-------------+---------------------------
 *   RUNNING  | BUTTON        | PAUSED      | spegne il LED
 *   RUNNING  | SENSOR_FAIL   | FAULT       | lampeggio veloce
 *   PAUSED   | BUTTON        | RUNNING     | riprende il lampeggio
 *   PAUSED   | SENSOR_FAIL   | FAULT       | lampeggio veloce
 *   FAULT    | SENSOR_OK     | RUNNING     | riprende il lampeggio
 *   (altri)  |               | invariato   | evento ignorato
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    APP_STATE_RUNNING = 0,   /**< lampeggio regolato dal potenziometro */
    APP_STATE_PAUSED,        /**< LED spento, in attesa del pulsante */
    APP_STATE_FAULT,         /**< sensore guasto: lampeggio veloce, si riprova */
    APP_STATE_COUNT
} AppState;

/** Tempi dell'applicazione: pubblici perche' servono anche ai test. */
#define APP_SAMPLE_PERIOD_MS        10u   /**< lettura potenziometro e pulsante */
#define APP_FAULT_BLINK_MS         100u   /**< lampeggio in FAULT */
#define APP_FAULT_RETRY_MS         500u   /**< in FAULT si riprova il sensore ogni 500 ms */
#define APP_SENSOR_FAIL_THRESHOLD    3u   /**< errori consecutivi prima di andare in FAULT */
#define APP_BUTTON_STABLE_SAMPLES    3u   /**< debounce: 3 x 10 ms */

/**
 * Inizializza la logica (i driver devono essere gia' inizializzati).
 * hardware_ok = false -> si parte direttamente in FAULT.
 */
void blink_app_init(uint32_t now_ms, bool hardware_ok);

/**
 * Da chiamare a ogni giro del super-loop.
 * Il tempo arriva come parametro: cosi' nei test lo decidiamo noi.
 */
void blink_app_tick(uint32_t now_ms);

AppState    blink_app_get_state(void);
const char *blink_app_state_str(AppState state);

/** Intervallo di lampeggio attuale (ms tra due commutazioni del LED). */
uint32_t blink_app_get_interval_ms(void);

/** Ultima lettura filtrata del potenziometro (0..4095). */
uint16_t blink_app_get_pot_raw(void);

#endif /* BLINK_APP_H */

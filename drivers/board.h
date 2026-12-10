/*
 * board.h -- servizi di base della scheda Nucleo-G474RE:
 * clock, tempo, sleep, watchdog, causa dell'ultimo reset.
 * Livello: Drivers.
 *
 * Esiste perche' main.c (Application) non deve chiamare la HAL direttamente
 * (guida par. 10.1): main parla con la scheda tramite questo driver.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BOARD_OK = 0,
    BOARD_ERR_CLOCK,     /**< il clock non si e' configurato */
    BOARD_ERR_TIMER,     /**< il tick di sistema non e' partito */
    BOARD_ERR_WATCHDOG,  /**< il watchdog non si e' avviato */
} BoardStatus;

typedef enum {
    BOARD_RESET_POWER_ON = 0,
    BOARD_RESET_PIN,
    BOARD_RESET_SOFTWARE,
    BOARD_RESET_WATCHDOG,
    BOARD_RESET_FAULT,
    BOARD_RESET_OTHER,
} BoardResetReason;

/** Fase 1 dell'inizializzazione (guida par. 29.1): clock e tick da 1 ms. */
BoardStatus board_init(void);

/** Millisecondi dal boot (overflow dopo ~49 giorni: usare differenze). */
uint32_t board_millis(void);

/** Dorme fino al prossimo interrupt: chiude ogni giro del super-loop. */
void board_idle(void);

/** Fase 6 (guida par. 29.3): avvia il watchdog. Da chiamare per ultimo. */
BoardStatus board_watchdog_start(uint32_t timeout_ms);

/** Da chiamare a ogni giro del super-loop. */
void board_watchdog_feed(void);

/** Perche' ci siamo riavviati. */
BoardResetReason board_reset_reason(void);

/** Testo breve (max 8 caratteri) per log/display, es. "WATCHDOG". */
const char *board_reset_reason_str(BoardResetReason reason);

/** Dopo un reset per fault: indirizzo dell'istruzione colpevole (0 se non disponibile). */
uint32_t board_last_fault_pc(void);

#endif /* BOARD_H */

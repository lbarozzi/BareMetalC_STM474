/*
 * board.h -- servizi di base della scheda Nucleo-G474RE (clock, tempo, sleep).
 * Livello: Drivers.
 *
 * Esiste perche' main.c (Application) non deve chiamare la HAL direttamente
 * (guida par. 10.1): main parla con la scheda tramite questo driver.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

typedef enum {
    BOARD_OK = 0,
    BOARD_ERR_CLOCK,     /**< il clock non si e' configurato */
    BOARD_ERR_TIMER,     /**< il tick di sistema non e' partito */
} BoardStatus;

/** Fase 1 dell'inizializzazione (guida par. 29.1): clock e tick da 1 ms. */
BoardStatus board_init(void);

/** Millisecondi dal boot (overflow dopo ~49 giorni: usare differenze). */
uint32_t board_millis(void);

/** Dorme fino al prossimo interrupt: chiude ogni giro del super-loop. */
void board_idle(void);

#endif /* BOARD_H */

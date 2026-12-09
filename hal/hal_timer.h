/*
 * hal_timer.h -- base dei tempi del sistema (tick a 1 ms).
 * Livello: HAL.
 *
 * Sostituisce il delay a ciclo vuoto [NO-05]: il tempo e' misurato da una
 * periferica hardware (SysTick su STM32), quindi non dipende piu' dal
 * livello di ottimizzazione del compilatore.
 */
#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>
#include "hal_common.h"

/** Avvia il tick di sistema a 1 ms. Richiede hal_system_init() gia' eseguita. */
HalStatus hal_timer_init(void);

/**
 * Millisecondi trascorsi dal boot. Va in overflow dopo ~49 giorni:
 * confrontare SEMPRE con differenze, es. (now - t0) >= periodo.
 */
uint32_t hal_timer_get_ms(void);

/** Attesa bloccante. Da usare SOLO in inizializzazione, mai nel super-loop. */
void hal_timer_delay_ms(uint32_t ms);

#endif /* HAL_TIMER_H */

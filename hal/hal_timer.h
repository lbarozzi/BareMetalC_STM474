/*
 * hal_timer.h -- base dei tempi: un tick ogni millisecondo.
 * Livello: HAL (guida par. 9.3).
 *
 * PASSO 03: sostituisce il delay a ciclo vuoto [NO-05]. Il tempo lo misura
 * una periferica hardware (SysTick), quindi non dipende piu' dal livello
 * di ottimizzazione del compilatore.
 */
#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>

/** Avvia il tick da 1 ms. */
void hal_timer_init(void);

/** Millisecondi trascorsi dal boot. */
uint32_t hal_timer_get_ms(void);

/** Attesa di `ms` millisecondi; la CPU dorme invece di girare a vuoto. */
void hal_timer_delay_ms(uint32_t ms);

/** Interrupt del SysTick: il suo indirizzo va nella tabella dei vettori. */
void SysTick_Handler(void);

#endif /* HAL_TIMER_H */

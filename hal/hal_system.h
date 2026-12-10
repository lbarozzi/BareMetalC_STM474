/*
 * hal_system.h -- configurazione del clock di sistema.
 * Livello: HAL (guida par. 9.3, hal_system.h).
 *
 * PASSO 04: il clock non e' piu' "quello di default, speriamo" [NO-06]:
 * e' scelto e scritto qui, e chi ne ha bisogno lo chiede a questo modulo.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>
#include "hal_common.h"

/** Frequenza scelta per il core: HSI16, nessun PLL. */
#define HAL_SYSTEM_CLOCK_HZ  16000000u

/** Configura il clock: HSI16 come sorgente, prescaler a 1, 0 wait-state di flash. */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (usata dal timer per calcolare il millisecondo). */
uint32_t hal_system_clock_hz(void);

#endif /* HAL_SYSTEM_H */

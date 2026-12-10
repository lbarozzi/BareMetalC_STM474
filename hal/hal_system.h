/*
 * hal_system.h -- clock, reset e interrupt globali.
 * Livello: HAL.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>
#include "hal_common.h"

/**
 * Configura il clock di sistema in modo ESPLICITO [NO-06]:
 * HSI16 = 16 MHz, nessun PLL, 0 wait-state di flash.
 */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (utile ai driver che calcolano tempi). */
uint32_t hal_system_core_clock_hz(void);

/** Mette la CPU in sleep fino al prossimo interrupt (es. il tick da 1 ms). */
void hal_system_idle(void);

/** Reset software della MCU. Non ritorna. */
void hal_system_reset(void);

void hal_enable_interrupts(void);
void hal_disable_interrupts(void);

#endif /* HAL_SYSTEM_H */

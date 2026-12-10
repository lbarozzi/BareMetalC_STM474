/*
 * hal_watchdog.h -- watchdog indipendente [NO-12].
 * Livello: HAL.
 *
 * Una volta avviato NON si puo' fermare: se il super-loop smette di
 * chiamare hal_watchdog_feed() entro il timeout, la MCU si resetta.
 */
#ifndef HAL_WATCHDOG_H
#define HAL_WATCHDOG_H

#include <stdint.h>
#include "hal_common.h"

/** Avvia il watchdog. timeout_ms: 1..4095. Da chiamare PER ULTIMO (guida par. 29.3). */
HalStatus hal_watchdog_start(uint32_t timeout_ms);

/** "Dar da mangiare" al watchdog: riparte il conto alla rovescia. */
void hal_watchdog_feed(void);

#endif /* HAL_WATCHDOG_H */

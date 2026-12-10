/*
 * pot_driver.h -- il potenziometro su A0.
 * Livello: Drivers (guida par. 8 e 30).
 */
#ifndef POT_DRIVER_H
#define POT_DRIVER_H

#include <stdint.h>
#include "hal_common.h"

/** Prepara la lettura del potenziometro (ADC). */
HalStatus pot_init(void);

/** Posizione grezza del potenziometro: 0 (tutto a sinistra) .. 4095 (tutto a destra). */
HalStatus pot_read_raw(uint16_t *out_value);

#endif /* POT_DRIVER_H */

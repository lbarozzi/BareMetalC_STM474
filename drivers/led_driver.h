/*
 * led_driver.h -- il LED di stato.
 * Livello: Drivers (guida par. 8 e 30): parla di "LED acceso/spento",
 * non di pin, porte o registri.
 */
#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <stdbool.h>
#include "hal_common.h"

/** Configura il pin del LED come uscita e lo spegne. */
HalStatus led_init(void);

/** Accende (true) o spegne (false) il LED. */
HalStatus led_set(bool on);

#endif /* LED_DRIVER_H */

/*
 * button_driver.h -- il pulsante utente B1.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 17: dice solo se il pulsante e' premuto IN QUESTO ISTANTE (polarita'
 * gia' gestita). Il debounce e' logica, quindi sta in services/debounce
 * e si testa sul PC (guida par. 30.2: cosa NON fa un driver).
 */
#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include <stdbool.h>
#include "hal_common.h"

/** Configura il pin del pulsante come ingresso. */
HalStatus button_init(void);

/** *out_pressed = true se B1 e' premuto adesso (segnale grezzo, con rimbalzi). */
HalStatus button_read(bool *out_pressed);

#endif /* BUTTON_DRIVER_H */

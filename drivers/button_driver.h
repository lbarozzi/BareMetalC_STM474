/*
 * button_driver.h -- pulsanti della scheda (lettura del livello, senza debounce).
 * Livello: Drivers.
 *
 * Il debounce e' logica (decidere quando un segnale e' "stabile"): sta nel
 * servizio services/debounce, testabile su PC (guida par. 30.2).
 */
#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include <stdbool.h>

typedef enum {
    BUTTON_OK = 0,
    BUTTON_ERR_PARAM,
    BUTTON_ERR_HW,
} ButtonStatus;

typedef enum {
    BUTTON_USER = 0,     /**< B1 blu della Nucleo */
    BUTTON_COUNT
} ButtonId;

ButtonStatus button_driver_init(void);

/** true se il pulsante e' premuto in questo istante (polarita' gia' gestita). */
bool button_driver_is_pressed(ButtonId button);

#endif /* BUTTON_DRIVER_H */

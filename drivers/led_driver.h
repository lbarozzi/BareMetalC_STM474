/*
 * led_driver.h -- LED di segnalazione della scheda.
 * Livello: Drivers.
 *
 * I livelli superiori parlano di LED_STATUS, non di "PA5":
 * la corrispondenza con i pin fisici e' nascosta nel .c (guida par. 8.2).
 */
#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <stdbool.h>

typedef enum {
    LED_OK = 0,
    LED_ERR_PARAM,       /**< LedId non valido */
    LED_ERR_HW,          /**< la HAL ha restituito errore */
} LedStatus;

typedef enum {
    LED_STATUS = 0,      /**< LD2 verde della Nucleo */
    LED_COUNT
} LedId;

/** Configura i pin di tutti i LED e li spegne. */
LedStatus led_driver_init(void);

LedStatus led_driver_set(LedId led, bool on);
LedStatus led_driver_toggle(LedId led);

#endif /* LED_DRIVER_H */

/*
 * pot_driver.h -- potenziometro collegato all'ingresso analogico A0.
 * Livello: Drivers.
 *
 * Il driver legge e basta: NON filtra, NON converte in millisecondi
 * (quello e' compito del servizio blink_rate, guida par. 30.2).
 */
#ifndef POT_DRIVER_H
#define POT_DRIVER_H

#include <stdint.h>

#define POT_RAW_MAX  4095u   /**< fondo scala: ADC a 12 bit */

typedef enum {
    POT_OK = 0,
    POT_ERR_PARAM,       /**< puntatore nullo */
    POT_ERR_HW,          /**< ADC non inizializzato o in timeout */
} PotStatus;

/** Configura pin analogico e ADC. */
PotStatus pot_driver_init(void);

/** Legge la posizione grezza (0..POT_RAW_MAX). */
PotStatus pot_driver_read_raw(uint16_t *out_raw);

#endif /* POT_DRIVER_H */

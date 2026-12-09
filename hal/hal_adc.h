/*
 * hal_adc.h -- conversione analogico/digitale, una lettura alla volta.
 * Livello: HAL.
 *
 * Nota: la guida (par. 9.3) mostra la forma semplificata
 *     uint16_t hal_adc_read(uint8_t channel);
 * Qui applichiamo il principio 5 del par. 19.1 ("mai void / mai valore
 * senza esito per funzioni I/O"): il valore esce dal parametro, l'esito
 * dal valore di ritorno.
 */
#ifndef HAL_ADC_H
#define HAL_ADC_H

#include <stdint.h>
#include "hal_common.h"

/** Accende e calibra l'ADC. Restituisce HAL_ERR_TIMEOUT se non risponde. */
HalStatus hal_adc_init(void);

/** Converte il canale fisico indicato (risultato a 12 bit: 0..4095). */
HalStatus hal_adc_read(uint8_t channel, uint16_t *out_value);

#endif /* HAL_ADC_H */

/*
 * hal_adc_mock.h -- comandi per i TEST: decidere cosa "legge" l'ADC finto.
 */
#ifndef HAL_ADC_MOCK_H
#define HAL_ADC_MOCK_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_adc.h"

void hal_adc_mock_reset(void);

/** Valore restituito dalle prossime letture del canale fisico `channel`. */
void hal_adc_mock_set_value(uint8_t channel, uint16_t value);

/** Simula un guasto: le letture restituiscono HAL_ERR_TIMEOUT. */
void hal_adc_mock_set_fail(bool fail);

/** Simula un guasto gia' all'inizializzazione. */
void hal_adc_mock_set_init_fail(bool fail);

/** Numero di letture eseguite (per verificare la frequenza di campionamento). */
unsigned hal_adc_mock_read_count(void);

#endif /* HAL_ADC_MOCK_H */

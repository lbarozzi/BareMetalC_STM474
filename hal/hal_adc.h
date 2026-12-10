/*
 * hal_adc.h -- lettura dell'ingresso analogico.
 * Livello: HAL (guida par. 9).
 *
 * PASSO 01: interfaccia minima, sa leggere solo A0 (PA0 = ADC1_IN1).
 */
#ifndef HAL_ADC_H
#define HAL_ADC_H

#include <stdint.h>

/** Accende, calibra e abilita l'ADC1 sul canale di A0. */
void hal_adc_init(void);

/** Esegue una conversione di A0 e restituisce il valore a 12 bit (0..4095). */
uint16_t hal_adc_read_an0(void);

#endif /* HAL_ADC_H */

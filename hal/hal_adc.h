/*
 * hal_adc.h -- lettura dell'ingresso analogico.
 * Livello: HAL (guida par. 9).
 *
 * PASSO 01: interfaccia minima, sa leggere solo A0 (PA0 = ADC1_IN1).
 * PASSO 08: le funzioni restituiscono un esito; il valore esce dal parametro.
 *   (La guida, par. 9.3, mostra la forma semplificata "uint16_t hal_adc_read()":
 *   in caso di timeout, che valore restituirebbe?)
 */
#ifndef HAL_ADC_H
#define HAL_ADC_H

#include <stdint.h>
#include "hal_common.h"

/** Accende, calibra e abilita l'ADC1. HAL_ERR_TIMEOUT se non risponde. */
HalStatus hal_adc_init(void);

/** Converte A0 e scrive il valore a 12 bit (0..4095) in *out_value. */
HalStatus hal_adc_read_an0(uint16_t *out_value);

#endif /* HAL_ADC_H */

/*
 * blink_rate.c -- implementazione di blink_rate.h.
 * Livello: Services. Solo aritmetica: nessun #include della HAL.
 */
#include "blink_rate.h"

void adc_filter_init(AdcFilter *f)
{
    for (uint32_t i = 0; i < ADC_FILTER_LEN; i++) {
        f->samples[i] = 0u;
    }
    f->sum   = 0u;
    f->index = 0u;
    f->count = 0u;
}

uint16_t adc_filter_add(AdcFilter *f, uint16_t sample)
{
    /* Media mobile con somma corrente: si toglie il campione piu' vecchio e
       si aggiunge il nuovo, senza risommare tutto il buffer a ogni chiamata. */
    f->sum -= f->samples[f->index];
    f->samples[f->index] = sample;
    f->sum += sample;
    f->index = (uint8_t)((f->index + 1u) % ADC_FILTER_LEN);
    if (f->count < ADC_FILTER_LEN) {
        f->count++;                    /* all'avvio si media su quelli che ci sono */
    }
    return (uint16_t)(f->sum / f->count);
}

uint32_t blink_period_from_adc(uint16_t adc_value)
{
    if (adc_value > ADC_FULL_SCALE) {
        adc_value = ADC_FULL_SCALE;    /* difesa: un valore fuori scala non allunga il periodo */
    }
    /* Proporzione lineare: MIN + valore * (MAX - MIN) / fondo_scala */
    return BLINK_PERIOD_MIN_MS
         + ((uint32_t)adc_value * (BLINK_PERIOD_MAX_MS - BLINK_PERIOD_MIN_MS)) / ADC_FULL_SCALE;
}

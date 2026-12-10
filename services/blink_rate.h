/*
 * blink_rate.h -- dal valore del potenziometro al periodo di lampeggio.
 * Livello: Services (guida par. 7 e 5.1): logica pura, NESSUN registro,
 * nessuna dipendenza dalla HAL. Per questo si potra' provare sul PC (passo 14).
 *
 * PASSO 10: la "formula magica" [NO-02] diventa una funzione con nome e
 * costanti con nome; le letture passano da un filtro a media mobile [NO-10].
 */
#ifndef BLINK_RATE_H
#define BLINK_RATE_H

#include <stdint.h>

#define BLINK_PERIOD_MIN_MS   150u    /* potenziometro tutto a sinistra */
#define BLINK_PERIOD_MAX_MS  2200u    /* potenziometro tutto a destra */
#define ADC_FULL_SCALE       4095u    /* ADC a 12 bit */

#define ADC_FILTER_LEN          8u    /* campioni mediati: 8 x 20 ms = 160 ms di "memoria" */

/* Stato del filtro: lo possiede chi lo usa (nessuna variabile globale nascosta) */
typedef struct {
    uint16_t samples[ADC_FILTER_LEN];
    uint32_t sum;
    uint8_t  index;
    uint8_t  count;
} AdcFilter;

/** Azzera il filtro. */
void adc_filter_init(AdcFilter *f);

/** Aggiunge un campione e restituisce la media degli ultimi ADC_FILTER_LEN. */
uint16_t adc_filter_add(AdcFilter *f, uint16_t sample);

/** Converte un valore ADC (0..4095) in periodo (BLINK_PERIOD_MIN_MS..MAX_MS). */
uint32_t blink_period_from_adc(uint16_t adc_value);

#endif /* BLINK_RATE_H */

/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 * Richiede hal_timer_init() gia' eseguita (usa il tick per ritardi e timeout).
 *
 * PASSO 05: nomi CMSIS.
 * PASSO 08: ogni attesa ha un timeout [NO-08]; gli errori tornano al chiamante.
 */
#include "hal_adc.h"
#include "hal_timer.h"
#include "stm32g4xx.h"

#define ADC_CH_AN0             1u   /* PA0 = ADC1_IN1 (datasheet, tabella dei pin) */
#define ADC_SAMPLE_640_CYCLES  7u   /* campionamento lungo: il potenziometro ha impedenza alta */
#define ADC_TIMEOUT_MS         5u   /* una conversione dura ~40 us: 5 ms e' un margine largo */

/* Attende che (reg & mask) == expected, ma al massimo ADC_TIMEOUT_MS [NO-08] */
static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    uint32_t start = hal_timer_get_ms();
    while ((*reg & mask) != expected) {
        if ((hal_timer_get_ms() - start) > ADC_TIMEOUT_MS) {
            return HAL_ERR_TIMEOUT;
        }
    }
    return HAL_OK;
}

HalStatus hal_adc_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;

    ADC12_COMMON->CCR |= ADC_CCR_CKMODE_0;   /* CKMODE = 01: clock sincrono HCLK/1 */
    ADC1->CR &= ~ADC_CR_DEEPPWD;             /* esce da deep power down */
    ADC1->CR |= ADC_CR_ADVREGEN;             /* abilita il regolatore interno */
    hal_timer_delay_ms(1);                   /* >= 20 us per il regolatore */

    ADC1->CR |= ADC_CR_ADCAL;                /* calibrazione */
    if (wait_bits(&ADC1->CR, ADC_CR_ADCAL, 0u) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }
    ADC1->SMPR1 = ADC_SAMPLE_640_CYCLES << ADC_SMPR1_SMP1_Pos;
    ADC1->SQR1  = ADC_CH_AN0 << ADC_SQR1_SQ1_Pos;   /* 1 conversione, canale 1 */

    ADC1->ISR = ADC_ISR_ADRDY;               /* i flag di ISR si cancellano scrivendo 1 */
    ADC1->CR |= ADC_CR_ADEN;
    return wait_bits(&ADC1->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY);
}

HalStatus hal_adc_read_an0(uint16_t *out_value)
{
    if (out_value == 0) {
        return HAL_ERR_PARAM;
    }
    if ((ADC1->CR & ADC_CR_ADEN) == 0u) {
        return HAL_ERR_NOT_READY;            /* hal_adc_init() non chiamata o fallita */
    }
    ADC1->CR |= ADC_CR_ADSTART;
    if (wait_bits(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }
    *out_value = (uint16_t)(ADC1->DR & 0x0FFFu);   /* leggere DR azzera EOC */
    return HAL_OK;
}

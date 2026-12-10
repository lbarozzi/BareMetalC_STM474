/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 * Richiede hal_timer_init() gia' eseguita (usa hal_timer_delay_ms).
 *
 * PASSO 05: registri e bit con i nomi CMSIS (stm32g4xx.h) invece degli
 * indirizzi scritti a mano [NO-02]. main.c non cambia di una riga.
 */
#include "hal_adc.h"
#include "hal_timer.h"
#include "stm32g4xx.h"

#define ADC_CH_AN0             1u   /* PA0 = ADC1_IN1 (datasheet, tabella dei pin) */
#define ADC_SAMPLE_640_CYCLES  7u   /* campionamento lungo: il potenziometro ha impedenza alta */

void hal_adc_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;

    ADC12_COMMON->CCR |= ADC_CCR_CKMODE_0;   /* CKMODE = 01: clock sincrono HCLK/1 */
    ADC1->CR &= ~ADC_CR_DEEPPWD;             /* esce da deep power down */
    ADC1->CR |= ADC_CR_ADVREGEN;             /* abilita il regolatore interno */
    hal_timer_delay_ms(1);                   /* >= 20 us per il regolatore */
    ADC1->CR |= ADC_CR_ADCAL;                /* calibrazione */
    while (ADC1->CR & ADC_CR_ADCAL);         /* attesa senza timeout [NO-08] (passo 08) */
    ADC1->SMPR1 = ADC_SAMPLE_640_CYCLES << ADC_SMPR1_SMP1_Pos;
    ADC1->SQR1  = ADC_CH_AN0 << ADC_SQR1_SQ1_Pos;   /* 1 conversione, canale 1 */
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY));    /* [NO-08] */
}

uint16_t hal_adc_read_an0(void)
{
    ADC1->CR |= ADC_CR_ADSTART;
    while (!(ADC1->ISR & ADC_ISR_EOC));      /* [NO-08] */
    return (uint16_t)ADC1->DR;
}

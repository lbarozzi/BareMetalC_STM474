/*
 * hal_adc_stm32.c -- ADC1 dello STM32G474, conversione singola software-triggered.
 * Livello: HAL.
 * Prerequisito: hal_timer_init() gia' chiamata (i timeout usano il tick).
 */
#include "hal_adc.h"
#include "hal_timer.h"
#include "stm32g4xx.h"

#define ADC_TIMEOUT_MS        5u    /* una conversione dura ~40 us: 5 ms e' larghissimo */
#define ADC_MAX_CHANNEL       18u   /* ADC1: canali 1..18 */
#define ADC_SAMPLE_640_CYCLES 7u    /* SMPx = 111: impedenza del potenziometro alta -> campionamento lungo */

/* Attende che (reg & mask) valga `expected` entro ADC_TIMEOUT_MS [NO-08] */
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

static void set_sampling_time(uint8_t channel)
{
    if (channel <= 9u) {
        uint32_t shift = ADC_SMPR1_SMP0_Pos + 3u * channel;
        ADC1->SMPR1 = (ADC1->SMPR1 & ~(7uL << shift)) | (ADC_SAMPLE_640_CYCLES << shift);
    } else {
        uint32_t shift = ADC_SMPR2_SMP10_Pos + 3u * (channel - 10u);
        ADC1->SMPR2 = (ADC1->SMPR2 & ~(7uL << shift)) | (ADC_SAMPLE_640_CYCLES << shift);
    }
}

HalStatus hal_adc_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;
    (void)RCC->AHB2ENR;

    ADC12_COMMON->CCR = (ADC12_COMMON->CCR & ~ADC_CCR_CKMODE) | ADC_CCR_CKMODE_0; /* HCLK/1 */

    ADC1->CR &= ~ADC_CR_DEEPPWD;           /* esce da deep power down */
    ADC1->CR |= ADC_CR_ADVREGEN;           /* regolatore interno */
    hal_timer_delay_ms(1);                 /* t_ADCVREG_STUP >= 20 us: 1 ms e' un margine documentato */

    ADC1->CR |= ADC_CR_ADCAL;              /* calibrazione single-ended */
    if (wait_bits(&ADC1->CR, ADC_CR_ADCAL, 0u) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }

    ADC1->ISR = ADC_ISR_ADRDY;             /* i flag ISR si cancellano scrivendo 1 */
    ADC1->CR |= ADC_CR_ADEN;
    return wait_bits(&ADC1->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY);
}

HalStatus hal_adc_read(uint8_t channel, uint16_t *out_value)
{
    if (out_value == 0 || channel == 0u || channel > ADC_MAX_CHANNEL) {
        return HAL_ERR_PARAM;
    }
    if ((ADC1->CR & ADC_CR_ADEN) == 0u) {
        return HAL_ERR_BUS;                /* hal_adc_init() non chiamata o fallita */
    }

    set_sampling_time(channel);
    ADC1->SQR1 = (uint32_t)channel << ADC_SQR1_SQ1_Pos;   /* L = 0: una sola conversione */

    ADC1->ISR = ADC_ISR_EOC | ADC_ISR_OVR;
    ADC1->CR |= ADC_CR_ADSTART;
    if (wait_bits(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }
    *out_value = (uint16_t)(ADC1->DR & 0x0FFFu);           /* la lettura di DR azzera EOC */
    return HAL_OK;
}

/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 01: e' lo stesso codice che stava in main.c, solo SPOSTATO qui.
 * Restano i difetti [NO-xx]: li correggeremo nei prossimi passi,
 * ma ora sappiamo DOVE correggerli: in un solo file.
 */
#include "hal_adc.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR   REG(0x4002104C)
#define ADC1_ISR      REG(0x50000000)
#define ADC1_CR       REG(0x50000008)
#define ADC1_SMPR1    REG(0x50000014)
#define ADC1_SQR1     REG(0x50000030)
#define ADC1_DR       REG(0x50000040)
#define ADC12_CCR     REG(0x50000308)

/* Attesa per l'avvio del regolatore (>= 20 us): ciclo vuoto [NO-05] (passo 03) */
static void wait_regulator(void)
{
    for (volatile uint32_t n = 0; n < 1600u; n++) {
    }
}

void hal_adc_init(void)
{
    RCC_AHB2ENR |= (1 << 13);                /* clock ADC12 */

    ADC12_CCR |= (1 << 16);                  /* CKMODE = HCLK/1 */
    ADC1_CR &= ~(1u << 29);                  /* esce da deep power down */
    ADC1_CR |= (1 << 28);                    /* abilita regolatore */
    wait_regulator();
    ADC1_CR |= (1u << 31);                   /* calibrazione */
    while (ADC1_CR & (1u << 31));            /* attesa senza timeout [NO-08] */
    ADC1_SMPR1 = 7 << 3;                     /* sampling CH1 */
    ADC1_SQR1 = 1 << 6;                      /* SQ1 = canale 1 (PA0) */
    ADC1_CR |= 1;                            /* ADEN */
    while (!(ADC1_ISR & 1));                 /* attesa ADRDY senza timeout [NO-08] */
}

uint16_t hal_adc_read_an0(void)
{
    ADC1_CR |= 4;                            /* ADSTART */
    while (!(ADC1_ISR & 4));                 /* attesa EOC senza timeout [NO-08] */
    return (uint16_t)ADC1_DR;
}

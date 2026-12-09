/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 1 del Lab 4: stesso comportamento del passo 0, ma
 *   - startup e vettori di interrupt NON sono piu' qui: arrivano da CMSIS
 *     (platform/stm32g474/startup_stm32g474xx.s + system_stm32g4xx.c)   -> risolve [NO-01] (in parte)
 *   - niente piu' indirizzi scritti a mano: si usano i nomi CMSIS
 *     (ADC1->CR, ADC_CR_ADEN, ...)                                        -> risolve [NO-02]
 *
 * I marcatori [NO-xx] ancora presenti verranno risolti nei passi successivi.
 */

#include <stdint.h>
#include "stm32g4xx.h"   /* header CMSIS del device: registri e bit con un nome */

/* ---- Ancora globali [NO-03]: le sistemiamo al passo 3 ---- */
int valore;
int ritardo;
int i, j;

/* ---- Delay a ciclo vuoto [NO-05]: lo sostituiamo con SysTick al passo 2 ---- */
void aspetta(int ms)
{
    for (i = 0; i < ms; i++)
        for (j = 0; j < 1600; j++)
            __NOP();                         /* intrinseco CMSIS al posto di __asm__ */
}

int main(void)
{
    /* Clock: HSI16 di default [NO-06] (passo 2) */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_ADC12EN;

    GPIOA->MODER = 0xABFFF7FF;               /* ancora [NO-07]: lo correggiamo nella HAL GPIO */

    ADC12_COMMON->CCR |= ADC_CCR_CKMODE_0;   /* CKMODE = 01: clock sincrono HCLK/1 */
    ADC1->CR &= ~ADC_CR_DEEPPWD;             /* esce da deep power down */
    ADC1->CR |= ADC_CR_ADVREGEN;             /* abilita il regolatore interno */
    aspetta(1);                              /* t_ADCVREG_STUP = 20 us (datasheet) */
    ADC1->CR |= ADC_CR_ADCAL;                /* calibrazione */
    while (ADC1->CR & ADC_CR_ADCAL);         /* [NO-08] senza timeout */
    ADC1->SMPR1 = 7U << ADC_SMPR1_SMP1_Pos;  /* tempo di campionamento CH1 = 640.5 cicli */
    ADC1->SQR1  = 1U << ADC_SQR1_SQ1_Pos;    /* 1 conversione (L=0), SQ1 = canale 1 (PA0) */
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY));    /* [NO-08] */

    while (1) {                              /* [NO-09] super-loop bloccante */
        ADC1->CR |= ADC_CR_ADSTART;
        while (!(ADC1->ISR & ADC_ISR_EOC));  /* [NO-08] */
        valore = ADC1->DR;                   /* [NO-10] */

        ritardo = valore / 2 + 150;          /* ancora magico: lo spostiamo in un servizio al passo 3 */

        GPIOA->ODR ^= GPIO_ODR_OD5;          /* [NO-11] */

        aspetta(ritardo);                    /* [NO-05][NO-09] */
        /* [NO-12] nessun watchdog (passo 4) */
    }
}

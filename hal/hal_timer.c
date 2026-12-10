/*
 * hal_timer.c -- implementazione di hal_timer.h con il SysTick del Cortex-M4.
 * Livello: HAL.
 */
#include "hal_timer.h"

/* Registri del SysTick: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define SYST_CSR   REG(0xE000E010)   /* controllo e stato */
#define SYST_RVR   REG(0xE000E014)   /* valore di ricarica */
#define SYST_CVR   REG(0xE000E018)   /* valore corrente */

#define SYST_CSR_ENABLE     (1u << 0)
#define SYST_CSR_TICKINT    (1u << 1)   /* genera l'interrupt a ogni giro */
#define SYST_CSR_CLKSOURCE  (1u << 2)   /* clock = clock del core */

/* Il core gira a 16 MHz (HSI16 di default): 16000 cicli = 1 ms.
   Valore ancora "supposto" [NO-06]: al passo 04 arrivera' da hal_system. */
#define TICKS_PER_MS  16000u

/* volatile: scritta nell'interrupt, letta nel programma principale */
static volatile uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

void hal_timer_init(void)
{
    ms_ticks = 0u;
    SYST_RVR = TICKS_PER_MS - 1u;    /* conta da 15999 a 0: 16000 cicli */
    SYST_CVR = 0u;
    SYST_CSR = SYST_CSR_CLKSOURCE | SYST_CSR_TICKINT | SYST_CSR_ENABLE;
}

uint32_t hal_timer_get_ms(void)
{
    return ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) {
        __asm__ volatile ("wfi");    /* Wait For Interrupt: dorme fino al prossimo tick */
    }
}

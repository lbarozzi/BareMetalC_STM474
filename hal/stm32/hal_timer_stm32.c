/*
 * hal_timer_stm32.c -- tick di sistema a 1 ms con il SysTick del Cortex-M4.
 * Livello: HAL.
 */
#include "hal_timer.h"
#include "stm32g4xx.h"

#define TICK_HZ           1000u   /* 1 tick = 1 ms */
#define SYSTICK_PRIORITY  15u     /* priorita' piu' bassa: non disturba gli altri IRQ */

/* volatile: viene scritta in interrupt e letta nel super-loop */
static volatile uint32_t s_ms_ticks;

/* Nome imposto dalla tabella dei vettori CMSIS (startup_stm32g474xx.s) */
void SysTick_Handler(void)
{
    s_ms_ticks++;
}

HalStatus hal_timer_init(void)
{
    s_ms_ticks = 0u;
    /* SysTick_Config() e' una funzione CMSIS: ritorna 1 se il valore non sta in 24 bit */
    if (SysTick_Config(SystemCoreClock / TICK_HZ) != 0u) {
        return HAL_ERR_PARAM;
    }
    NVIC_SetPriority(SysTick_IRQn, SYSTICK_PRIORITY);
    return HAL_OK;
}

uint32_t hal_timer_get_ms(void)
{
    /* Lettura a 32 bit allineata: atomica su Cortex-M, non serve disabilitare gli IRQ */
    return s_ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = hal_timer_get_ms();
    while ((hal_timer_get_ms() - start) < ms) {
        __WFI();   /* dorme fino al prossimo interrupt (il SysTick): niente CPU al 100% */
    }
}

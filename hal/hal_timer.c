/*
 * hal_timer.c -- implementazione di hal_timer.h con il SysTick del Cortex-M4.
 * Livello: HAL.
 * Richiede hal_system_init() gia' eseguita.
 *
 * PASSO 05: SysTick_Config() e __WFI() sono funzioni CMSIS standard,
 * identiche su ogni Cortex-M di qualsiasi produttore.
 */
#include "hal_timer.h"
#include "hal_system.h"
#include "stm32g4xx.h"

/* volatile: scritta nell'interrupt, letta nel programma principale */
static volatile uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

HalStatus hal_timer_init(void)
{
    ms_ticks = 0u;
    /* PASSO 08: SysTick_Config() restituisce 1 se il valore non sta nei 24 bit del contatore */
    return (SysTick_Config(hal_system_clock_hz() / 1000u) == 0u) ? HAL_OK : HAL_ERR_PARAM;
}

uint32_t hal_timer_get_ms(void)
{
    return ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) {
        __WFI();                     /* dorme fino al prossimo tick */
    }
}

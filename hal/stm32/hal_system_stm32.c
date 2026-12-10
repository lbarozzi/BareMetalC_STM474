/*
 * hal_system_stm32.c -- clock e reset per STM32G474.
 * Livello: HAL.
 */
#include "hal_system.h"
#include "stm32g4xx.h"

/* Limite di attesa per i flag del clock: il tick non esiste ancora, quindi si contano cicli */
#define CLOCK_READY_MAX_LOOPS  100000u

static HalStatus wait_flag_set(volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t n = 0; n < CLOCK_READY_MAX_LOOPS; n++) {
        if ((*reg & mask) != 0u) {
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;            /* niente while() infinito [NO-08] */
}

HalStatus hal_system_init(void)
{
    /* 1. HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    if (wait_flag_set(&RCC->CR, RCC_CR_HSIRDY) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }

    /* 2. Flash: 0 wait-state bastano fino a 20 MHz (RM0440, tabella 9).
          Prefetch e cache accese. Va impostato PRIMA di alzare la frequenza. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Prescaler AHB/APB1/APB2 = 1 (richiesto anche dall'ADC in modo sincrono) */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. SYSCLK = HSI16 (SW = 01) e verifica che lo switch sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    for (uint32_t n = 0; n < CLOCK_READY_MAX_LOOPS; n++) {
        if ((RCC->CFGR & RCC_CFGR_SWS) == RCC_CFGR_SWS_0) {
            SystemCoreClockUpdate();   /* aggiorna la variabile CMSIS SystemCoreClock */
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

uint32_t hal_system_core_clock_hz(void)
{
    return SystemCoreClock;
}

void hal_system_idle(void)
{
    __WFI();   /* Wait For Interrupt: il core si ferma, le periferiche continuano */
}

void hal_system_reset(void)
{
    NVIC_SystemReset();
}

void hal_enable_interrupts(void)  { __enable_irq(); }
void hal_disable_interrupts(void) { __disable_irq(); }

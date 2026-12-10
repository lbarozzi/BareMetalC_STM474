/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 05: registri e bit con i nomi CMSIS [NO-02].
 */
#include "hal_system.h"
#include "stm32g4xx.h"

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

void hal_system_init(void)
{
    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && !(RCC->CR & RCC_CR_HSIRDY); n++) {
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (RM0440). Prefetch e cache accese. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. Clock di sistema = HSI16 (SW = 01), e verifica che il cambio sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && (RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_0; n++) {
    }
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}

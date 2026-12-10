/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 */
#include "hal_system.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_CR      REG(0x40021000)
#define RCC_CFGR    REG(0x40021008)
#define FLASH_ACR   REG(0x40022000)

#define RCC_CR_HSION        (1u << 8)
#define RCC_CR_HSIRDY       (1u << 10)
#define RCC_CFGR_SW_MASK    (3u << 0)     /* sorgente del clock di sistema */
#define RCC_CFGR_SW_HSI     (1u << 0)
#define RCC_CFGR_SWS_MASK   (3u << 2)     /* sorgente effettivamente in uso */
#define RCC_CFGR_SWS_HSI    (1u << 2)
#define RCC_CFGR_PRESCALERS ((0xFu << 4) | (7u << 8) | (7u << 11))   /* HPRE, PPRE1, PPRE2 */
#define FLASH_ACR_LATENCY   (0xFu << 0)
#define FLASH_ACR_CACHES    ((1u << 8) | (1u << 9) | (1u << 10))     /* prefetch, I-cache, D-cache */

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

void hal_system_init(void)
{
    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC_CR |= RCC_CR_HSION;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && !(RCC_CR & RCC_CR_HSIRDY); n++) {
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (Reference Manual RM0440).
          Da impostare PRIMA di alzare la frequenza, se un giorno la alzeremo. */
    FLASH_ACR = (FLASH_ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_CACHES;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC_CFGR &= ~RCC_CFGR_PRESCALERS;

    /* 4. Clock di sistema = HSI16, e verifica che il cambio sia avvenuto */
    RCC_CFGR = (RCC_CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_HSI;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && (RCC_CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_HSI; n++) {
    }
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}

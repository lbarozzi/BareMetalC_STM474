/*
 * hal_watchdog_stm32.c -- IWDG (Independent Watchdog) dello STM32G4.
 * Livello: HAL.
 *
 * L'IWDG e' alimentato dall'oscillatore interno LSI (~32 kHz), indipendente
 * dal clock principale: funziona anche se il clock di sistema si guasta.
 */
#include "hal_watchdog.h"
#include "stm32g4xx.h"

#define IWDG_KEY_ENABLE   0xCCCCu   /* avvia il watchdog */
#define IWDG_KEY_UNLOCK   0x5555u   /* sblocca PR e RLR */
#define IWDG_KEY_RELOAD   0xAAAAu   /* ricarica il contatore */
#define IWDG_PR_DIV32     3u        /* 32 kHz / 32 = 1 kHz -> 1 conteggio = 1 ms */
#define IWDG_RLR_MAX      4095u
#define IWDG_SYNC_LOOPS   100000u

HalStatus hal_watchdog_start(uint32_t timeout_ms)
{
    if (timeout_ms == 0u || timeout_ms > IWDG_RLR_MAX) {
        return HAL_ERR_PARAM;
    }
    /* Quando il debugger ferma la CPU (breakpoint) il watchdog si ferma con lei:
       altrimenti ogni breakpoint causerebbe un reset dopo timeout_ms. */
    DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_IWDG_STOP;

    IWDG->KR  = IWDG_KEY_ENABLE;
    IWDG->KR  = IWDG_KEY_UNLOCK;
    IWDG->PR  = IWDG_PR_DIV32;
    IWDG->RLR = timeout_ms;

    /* Attende che i registri siano sincronizzati nel dominio LSI */
    for (uint32_t n = 0; n < IWDG_SYNC_LOOPS; n++) {
        if (IWDG->SR == 0u) {
            IWDG->KR = IWDG_KEY_RELOAD;
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

void hal_watchdog_feed(void)
{
    IWDG->KR = IWDG_KEY_RELOAD;
}

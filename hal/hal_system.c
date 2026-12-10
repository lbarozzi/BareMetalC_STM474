/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 05: registri e bit con i nomi CMSIS [NO-02].
 * PASSO 08: se il clock non parte, l'errore viene restituito.
 * PASSO 15: lettura della causa di reset da RCC->CSR.
 * PASSO 16: abilitazione dei fault dedicati e lettura della scatola nera.
 */
#include "hal_system.h"
#include "hal_fault_internal.h"
#include "stm32g4xx.h"

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

static HalResetCause  reset_cause = HAL_RESET_OTHER;
static bool           has_fault;
static HalFaultRecord last_fault;

/* Legge (e azzera) i flag di reset di RCC->CSR. L'ordine dei test conta:
   un reset da watchdog o software attiva ANCHE PINRSTF, il power-on attiva anche BORRSTF. */
static void capture_reset_cause(void)
{
    uint32_t csr = RCC->CSR;
    has_fault = hal_fault_take_record(&last_fault);

    if (has_fault)                   reset_cause = HAL_RESET_FAULT;    /* e' anche un reset software */
    else if (csr & RCC_CSR_IWDGRSTF) reset_cause = HAL_RESET_WATCHDOG;
    else if (csr & RCC_CSR_SFTRSTF)  reset_cause = HAL_RESET_SOFTWARE;
    else if (csr & RCC_CSR_BORRSTF)  reset_cause = HAL_RESET_POWER_ON;
    else if (csr & RCC_CSR_PINRSTF)  reset_cause = HAL_RESET_PIN;
    else                             reset_cause = HAL_RESET_OTHER;

    RCC->CSR |= RCC_CSR_RMVF;        /* azzera i flag: il prossimo reset partira' pulito */
}

/* Attende che (reg & mask) == expected, al massimo MAX_WAIT_LOOPS giri.
   Qui il tick non c'e' ancora: si contano i giri invece dei millisecondi. */
static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS; n++) {
        if ((*reg & mask) == expected) {
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

HalStatus hal_system_init(void)
{
    capture_reset_cause();

    /* PASSO 16: ogni tipo di fault ha il suo handler invece di finire tutto in HardFault */
    SCB->SHCSR |= SCB_SHCSR_MEMFAULTENA_Msk | SCB_SHCSR_BUSFAULTENA_Msk | SCB_SHCSR_USGFAULTENA_Msk;
    SCB->CCR   |= SCB_CCR_DIV_0_TRP_Msk;     /* divisione intera per zero -> UsageFault (di default da' 0!) */

    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    if (wait_bits(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (RM0440). Prefetch e cache accese. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. Clock di sistema = HSI16 (SW = 01), e verifica che il cambio sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    return wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_0);
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}

HalResetCause hal_system_get_reset_cause(void)
{
    return reset_cause;
}

bool hal_system_get_last_fault(HalFaultRecord *out)
{
    if (!has_fault || out == 0) {
        return false;
    }
    *out = last_fault;
    return true;
}

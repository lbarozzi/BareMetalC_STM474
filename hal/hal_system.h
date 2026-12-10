/*
 * hal_system.h -- clock, reset, fault e interrupt globali.
 * Livello: HAL.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Perche' la MCU si e' riavviata l'ultima volta. */
typedef enum {
    HAL_RESET_POWER_ON = 0,   /**< accensione / brown-out */
    HAL_RESET_PIN,            /**< pulsante RESET (nero) o debugger */
    HAL_RESET_SOFTWARE,       /**< hal_system_reset() */
    HAL_RESET_WATCHDOG,       /**< il watchdog non e' stato servito in tempo */
    HAL_RESET_FAULT,          /**< HardFault/BusFault/...: vedi hal_system_get_last_fault() */
    HAL_RESET_OTHER,
} HalResetCause;

/** "Scatola nera" lasciata dal fault handler prima del reset [NO-04]. */
typedef struct {
    uint32_t cfsr;   /**< Configurable Fault Status Register: QUALE errore */
    uint32_t hfsr;   /**< HardFault Status Register */
    uint32_t pc;     /**< istruzione che ha causato il fault (cercarla nel .map / con addr2line) */
    uint32_t lr;     /**< chi aveva chiamato la funzione */
} HalFaultRecord;

/**
 * Configura il clock di sistema in modo ESPLICITO [NO-06]:
 * HSI16 = 16 MHz, nessun PLL, 0 wait-state di flash.
 * Abilita anche i fault handler dedicati (MemManage, BusFault, UsageFault).
 */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (utile ai driver che calcolano tempi). */
uint32_t hal_system_core_clock_hz(void);

/** Causa dell'ultimo reset (letta una volta al boot e memorizzata). */
HalResetCause hal_system_get_reset_cause(void);

/** true se l'ultimo reset e' stato causato da un fault; copia i dettagli in *out. */
bool hal_system_get_last_fault(HalFaultRecord *out);

/** Mette la CPU in sleep fino al prossimo interrupt (es. il tick da 1 ms). */
void hal_system_idle(void);

/** Reset software della MCU. Non ritorna. */
void hal_system_reset(void);

void hal_enable_interrupts(void);
void hal_disable_interrupts(void);

#endif /* HAL_SYSTEM_H */

/*
 * hal_system.h -- configurazione del clock di sistema.
 * Livello: HAL (guida par. 9.3, hal_system.h).
 *
 * PASSO 04: il clock non e' piu' "quello di default, speriamo" [NO-06]:
 * e' scelto e scritto qui, e chi ne ha bisogno lo chiede a questo modulo.
 * PASSO 15: al boot si legge anche PERCHE' la MCU e' ripartita.
 * PASSO 16: fault handler dedicati; dopo un fault si sa dove e perche'.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Frequenza scelta per il core: HSI16, nessun PLL. */
#define HAL_SYSTEM_CLOCK_HZ  16000000u

/** Perche' la MCU e' ripartita (guida par. 29.1, fase 1). */
typedef enum {
    HAL_RESET_POWER_ON = 0,   /**< accensione / brown-out */
    HAL_RESET_PIN,            /**< pulsante RESET (nero) o debugger */
    HAL_RESET_SOFTWARE,       /**< reset chiesto dal firmware */
    HAL_RESET_WATCHDOG,       /**< il watchdog non e' stato servito in tempo */
    HAL_RESET_FAULT,          /**< HardFault/UsageFault/...: vedi hal_system_get_last_fault() */
    HAL_RESET_OTHER,
} HalResetCause;

/** "Scatola nera" lasciata dal fault handler prima del reset [NO-04]. */
typedef struct {
    uint32_t cfsr;   /**< Configurable Fault Status Register: QUALE errore */
    uint32_t hfsr;   /**< HardFault Status Register */
    uint32_t pc;     /**< istruzione che ha causato il fault (arm-none-eabi-addr2line -e firmware.elf <pc>) */
    uint32_t lr;     /**< da dove era stata chiamata la funzione */
} HalFaultRecord;

/** Configura il clock: HSI16 come sorgente, prescaler a 1, 0 wait-state di flash.
    Abilita anche i fault handler dedicati (MemManage, BusFault, UsageFault). */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (usata dal timer per calcolare il millisecondo). */
uint32_t hal_system_clock_hz(void);

/** Causa dell'ultimo reset (letta da hal_system_init() e memorizzata). */
HalResetCause hal_system_get_reset_cause(void);

/** true se l'ultimo reset e' stato causato da un fault; copia i dettagli in *out. */
bool hal_system_get_last_fault(HalFaultRecord *out);

#endif /* HAL_SYSTEM_H */

/*
 * hal_fault.c -- fault handler dedicati con "scatola nera" [NO-04].
 * Livello: HAL (guida par. 34.3).
 *
 * PASSO 16: invece di un unico Default_Handler che si blocca in silenzio:
 *   1. si salvano in RAM NON azzerata (.noinit, vedi linker script) i registri
 *      che spiegano il fault e l'indirizzo dell'istruzione colpevole;
 *   2. si fa un reset controllato.
 * Al boot successivo hal_system_get_reset_cause() restituisce HAL_RESET_FAULT
 * e hal_system_get_last_fault() fornisce i dettagli.
 */
#include <stdint.h>
#include "hal_fault_internal.h"
#include "stm32g4xx.h"

#define FAULT_MAGIC  0xFA017EC0u   /* "record valido": al power-on la RAM contiene valori casuali */

typedef struct {
    uint32_t       magic;
    HalFaultRecord rec;
} FaultBox;

/* .noinit: lo startup non la azzera, quindi sopravvive a NVIC_SystemReset() */
__attribute__((section(".noinit"))) static volatile FaultBox fault_box;

/* Chiamata dal trampolino assembly con il puntatore allo stack frame salvato dalla CPU:
   frame[0..3] = r0..r3, frame[4] = r12, frame[5] = lr, frame[6] = pc, frame[7] = xpsr */
__attribute__((used, noinline)) static void fault_record_and_reset(const uint32_t *frame)
{
    fault_box.rec.cfsr = SCB->CFSR;
    fault_box.rec.hfsr = SCB->HFSR;
    fault_box.rec.lr   = frame[5];
    fault_box.rec.pc   = frame[6];
    fault_box.magic    = FAULT_MAGIC;

    NVIC_SystemReset();          /* non ritorna */
}

/* Trampolino: capisce quale stack era in uso (MSP o PSP, bit 2 di LR) e passa il frame in r0.
   naked = il compilatore non aggiunge nulla, nemmeno il salvataggio dei registri. */
#define FAULT_TRAMPOLINE(name)                         \
    __attribute__((naked)) void name(void)             \
    {                                                  \
        __asm volatile(                                \
            "tst   lr, #4                 \n"          \
            "ite   eq                     \n"          \
            "mrseq r0, msp                \n"          \
            "mrsne r0, psp                \n"          \
            "b     fault_record_and_reset \n");        \
    }

/* Questi nomi sostituiscono i Default_Handler "weak" dello startup CMSIS */
FAULT_TRAMPOLINE(HardFault_Handler)
FAULT_TRAMPOLINE(MemManage_Handler)
FAULT_TRAMPOLINE(BusFault_Handler)
FAULT_TRAMPOLINE(UsageFault_Handler)

bool hal_fault_take_record(HalFaultRecord *out)
{
    if (fault_box.magic != FAULT_MAGIC) {
        return false;
    }
    out->cfsr = fault_box.rec.cfsr;
    out->hfsr = fault_box.rec.hfsr;
    out->pc   = fault_box.rec.pc;
    out->lr   = fault_box.rec.lr;
    fault_box.magic = 0u;        /* consumato: il prossimo reset non lo rivede */
    return true;
}

/*
 * hal_fault_stm32.c -- fault handler dedicati con "scatola nera" [NO-04].
 * Livello: HAL.
 *
 * Invece di un unico Default_Handler che si blocca in silenzio:
 *   1. salva in RAM non azzerata (.noinit) i registri che spiegano il fault
 *      e l'indirizzo dell'istruzione colpevole;
 *   2. fa un reset controllato.
 * Al boot successivo hal_system_get_reset_cause() restituisce HAL_RESET_FAULT
 * e hal_system_get_last_fault() fornisce i dettagli.
 */
#include <stdint.h>
#include "hal_fault_stm32.h"
#include "stm32g4xx.h"

#define FAULT_MAGIC  0xFA017EC0u   /* "record valido": la RAM al power-on contiene valori casuali */

typedef struct {
    uint32_t       magic;
    HalFaultRecord rec;
} FaultBox;

/* .noinit: definita nel linker script, non viene azzerata dallo startup */
__attribute__((section(".noinit"))) static volatile FaultBox s_box;

/* Chiamata dal trampolino assembly con il puntatore allo stack frame salvato dalla CPU:
   frame[0..3] = r0..r3, frame[4] = r12, frame[5] = lr, frame[6] = pc, frame[7] = xpsr */
__attribute__((used, noinline)) static void fault_record_and_reset(const uint32_t *frame)
{
    s_box.rec.cfsr = SCB->CFSR;
    s_box.rec.hfsr = SCB->HFSR;
    s_box.rec.lr   = frame[5];
    s_box.rec.pc   = frame[6];
    s_box.magic    = FAULT_MAGIC;

    if ((CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) != 0u) {
        __BKPT(0);   /* con il debugger collegato ci fermiamo qui: si ispeziona s_box */
    }
    NVIC_SystemReset();
}

/* Trampolino: capisce quale stack era in uso (MSP o PSP) e passa il frame in r0 */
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

/* Questi nomi sostituiscono i "weak" Default_Handler dello startup CMSIS */
FAULT_TRAMPOLINE(HardFault_Handler)
FAULT_TRAMPOLINE(MemManage_Handler)
FAULT_TRAMPOLINE(BusFault_Handler)
FAULT_TRAMPOLINE(UsageFault_Handler)

bool hal_fault_stm32_take_record(HalFaultRecord *out)
{
    if (s_box.magic != FAULT_MAGIC) {
        return false;
    }
    out->cfsr = s_box.rec.cfsr;
    out->hfsr = s_box.rec.hfsr;
    out->pc   = s_box.rec.pc;
    out->lr   = s_box.rec.lr;
    s_box.magic = 0u;          /* consumato: il prossimo reset non lo rivede */
    return true;
}

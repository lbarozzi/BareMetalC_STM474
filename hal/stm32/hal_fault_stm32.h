/*
 * hal_fault_stm32.h -- accesso PRIVATO (solo hal/stm32/) alla scatola nera dei fault.
 */
#ifndef HAL_FAULT_STM32_H
#define HAL_FAULT_STM32_H

#include <stdbool.h>
#include "hal_system.h"

/** Se c'e' un record di fault valido lo copia in *out, lo cancella e ritorna true. */
bool hal_fault_stm32_take_record(HalFaultRecord *out);

#endif /* HAL_FAULT_STM32_H */

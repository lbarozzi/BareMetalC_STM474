/*
 * hal_fault_internal.h -- USO INTERNO della HAL (hal_system.c <-> hal_fault.c).
 * I livelli superiori usano hal_system_get_last_fault().
 */
#ifndef HAL_FAULT_INTERNAL_H
#define HAL_FAULT_INTERNAL_H

#include <stdbool.h>
#include "hal_system.h"

/** Se il fault handler ha lasciato un record valido lo copia in *out, lo cancella e ritorna true. */
bool hal_fault_take_record(HalFaultRecord *out);

#endif /* HAL_FAULT_INTERNAL_H */

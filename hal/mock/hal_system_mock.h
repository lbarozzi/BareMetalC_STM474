/*
 * hal_system_mock.h -- comandi per i TEST di sistema e watchdog.
 */
#ifndef HAL_SYSTEM_MOCK_H
#define HAL_SYSTEM_MOCK_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_system.h"

void hal_system_mock_reset(void);
void hal_system_mock_set_reset_cause(HalResetCause cause);
void hal_system_mock_set_fault(const HalFaultRecord *rec);   /* NULL = nessun fault */
unsigned hal_system_mock_reset_requests(void);

unsigned hal_watchdog_mock_feed_count(void);
uint32_t hal_watchdog_mock_timeout_ms(void);   /* 0 = non avviato */

#endif /* HAL_SYSTEM_MOCK_H */

/*
 * hal_timer_mock.h -- comandi per i TEST: il tempo lo decide il test.
 */
#ifndef HAL_TIMER_MOCK_H
#define HAL_TIMER_MOCK_H

#include <stdint.h>
#include "hal_timer.h"

void hal_timer_mock_set_ms(uint32_t ms);
void hal_timer_mock_advance_ms(uint32_t ms);

#endif /* HAL_TIMER_MOCK_H */

/*
 * hal_timer_mock.c -- implementazione di hal_timer.h per i test su PC.
 * Nessuna attesa vera: hal_timer_delay_ms() fa solo avanzare il tempo finto.
 */
#include "hal_timer.h"
#include "hal_timer_mock.h"

static uint32_t s_now_ms;

HalStatus hal_timer_init(void)        { return HAL_OK; }
uint32_t  hal_timer_get_ms(void)      { return s_now_ms; }
void      hal_timer_delay_ms(uint32_t ms) { s_now_ms += ms; }

void hal_timer_mock_set_ms(uint32_t ms)     { s_now_ms = ms; }
void hal_timer_mock_advance_ms(uint32_t ms) { s_now_ms += ms; }

/*
 * hal_system_mock.c -- implementazione di hal_system.h e hal_watchdog.h per i test su PC.
 */
#include "hal_system.h"
#include "hal_watchdog.h"
#include "hal_system_mock.h"

static HalResetCause  s_cause;
static bool           s_has_fault;
static HalFaultRecord s_fault;
static unsigned       s_reset_requests;
static unsigned       s_feeds;
static uint32_t       s_wdg_timeout;

HalStatus     hal_system_init(void)           { return HAL_OK; }
uint32_t      hal_system_core_clock_hz(void)  { return 16000000u; }
HalResetCause hal_system_get_reset_cause(void){ return s_cause; }
void          hal_system_idle(void)           { }
void          hal_system_reset(void)          { s_reset_requests++; }
void          hal_enable_interrupts(void)     { }
void          hal_disable_interrupts(void)    { }

bool hal_system_get_last_fault(HalFaultRecord *out)
{
    if (!s_has_fault || out == 0) return false;
    *out = s_fault;
    return true;
}

HalStatus hal_watchdog_start(uint32_t timeout_ms)
{
    if (timeout_ms == 0u || timeout_ms > 4095u) return HAL_ERR_PARAM;
    s_wdg_timeout = timeout_ms;
    return HAL_OK;
}

void hal_watchdog_feed(void) { s_feeds++; }

/* ── Comandi per i test ── */

void hal_system_mock_reset(void)
{
    s_cause = HAL_RESET_POWER_ON;
    s_has_fault = false;
    s_reset_requests = 0u;
    s_feeds = 0u;
    s_wdg_timeout = 0u;
}

void hal_system_mock_set_reset_cause(HalResetCause cause) { s_cause = cause; }

void hal_system_mock_set_fault(const HalFaultRecord *rec)
{
    s_has_fault = (rec != 0);
    if (rec != 0) s_fault = *rec;
}

unsigned hal_system_mock_reset_requests(void) { return s_reset_requests; }
unsigned hal_watchdog_mock_feed_count(void)   { return s_feeds; }
uint32_t hal_watchdog_mock_timeout_ms(void)   { return s_wdg_timeout; }

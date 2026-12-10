/*
 * board.c -- vedi board.h.
 * Livello: Drivers (usa solo la HAL).
 */
#include "board.h"
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"

BoardStatus board_init(void)
{
    if (hal_system_init() != HAL_OK) {
        return BOARD_ERR_CLOCK;
    }
    if (hal_timer_init() != HAL_OK) {
        return BOARD_ERR_TIMER;
    }
    return BOARD_OK;
}

uint32_t board_millis(void)
{
    return hal_timer_get_ms();
}

void board_idle(void)
{
    hal_system_idle();
}

BoardStatus board_watchdog_start(uint32_t timeout_ms)
{
    return (hal_watchdog_start(timeout_ms) == HAL_OK) ? BOARD_OK : BOARD_ERR_WATCHDOG;
}

void board_watchdog_feed(void)
{
    hal_watchdog_feed();
}

BoardResetReason board_reset_reason(void)
{
    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_POWER_ON: return BOARD_RESET_POWER_ON;
    case HAL_RESET_PIN:      return BOARD_RESET_PIN;
    case HAL_RESET_SOFTWARE: return BOARD_RESET_SOFTWARE;
    case HAL_RESET_WATCHDOG: return BOARD_RESET_WATCHDOG;
    case HAL_RESET_FAULT:    return BOARD_RESET_FAULT;
    default:                 return BOARD_RESET_OTHER;
    }
}

const char *board_reset_reason_str(BoardResetReason reason)
{
    static const char *const names[] = {
        [BOARD_RESET_POWER_ON] = "POWER ON",
        [BOARD_RESET_PIN]      = "PIN",
        [BOARD_RESET_SOFTWARE] = "SOFTWARE",
        [BOARD_RESET_WATCHDOG] = "WATCHDOG",
        [BOARD_RESET_FAULT]    = "FAULT",
        [BOARD_RESET_OTHER]    = "OTHER",
    };
    return ((unsigned)reason <= (unsigned)BOARD_RESET_OTHER) ? names[reason] : "?";
}

uint32_t board_last_fault_pc(void)
{
    HalFaultRecord rec;
    return hal_system_get_last_fault(&rec) ? rec.pc : 0u;
}

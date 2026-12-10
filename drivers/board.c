/*
 * board.c -- vedi board.h.
 * Livello: Drivers (usa solo la HAL).
 */
#include "board.h"
#include "hal_system.h"
#include "hal_timer.h"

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

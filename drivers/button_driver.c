/*
 * button_driver.c -- implementazione di button_driver.h con la HAL GPIO.
 * Livello: Drivers.
 */
#include "button_driver.h"
#include "board.h"
#include "hal_gpio.h"

HalStatus button_init(void)
{
    return hal_gpio_init_input(BOARD_PIN_BUTTON);
}

HalStatus button_read(bool *out_pressed)
{
    if (out_pressed == 0) {
        return HAL_ERR_PARAM;
    }
    GpioState level;
    HalStatus st = hal_gpio_read(BOARD_PIN_BUTTON, &level);
    if (st == HAL_OK) {
        *out_pressed = (level == BOARD_BUTTON_PRESSED_LEVEL);
    }
    return st;
}

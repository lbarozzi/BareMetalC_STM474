/*
 * led_driver.c -- implementazione di led_driver.h con la HAL GPIO.
 * Livello: Drivers.
 */
#include "led_driver.h"
#include "board.h"
#include "hal_gpio.h"

HalStatus led_init(void)
{
    HalStatus st = hal_gpio_init_output(BOARD_PIN_LED);
    if (st != HAL_OK) {
        return st;
    }
    return led_set(false);
}

HalStatus led_set(bool on)
{
    /* LD2 e' collegato tra PA5 e massa: livello alto = acceso.
       Se una scheda lo avesse al contrario, si cambierebbe solo questa riga. */
    return hal_gpio_write(BOARD_PIN_LED, on ? GPIO_PIN_HIGH : GPIO_PIN_LOW);
}

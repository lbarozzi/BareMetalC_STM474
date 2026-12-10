/*
 * led_driver.c -- vedi led_driver.h.
 * Livello: Drivers (usa solo la HAL).
 */
#include "led_driver.h"
#include "hal_gpio.h"

/* Tabella di mapping: dominio applicativo -> pin fisico (guida par. 8.2) */
static const GpioPin s_led_pins[LED_COUNT] = {
    [LED_STATUS] = GPIO_PIN(GPIO_PORT_A, 5),   /* LD2, attivo alto */
};

LedStatus led_driver_init(void)
{
    for (int i = 0; i < (int)LED_COUNT; i++) {
        if (hal_gpio_init(s_led_pins[i], GPIO_MODE_OUTPUT) != HAL_OK ||
            hal_gpio_write(s_led_pins[i], GPIO_PIN_LOW) != HAL_OK) {
            return LED_ERR_HW;
        }
    }
    return LED_OK;
}

LedStatus led_driver_set(LedId led, bool on)
{
    if ((unsigned)led >= (unsigned)LED_COUNT) {
        return LED_ERR_PARAM;
    }
    HalStatus st = hal_gpio_write(s_led_pins[led], on ? GPIO_PIN_HIGH : GPIO_PIN_LOW);
    return (st == HAL_OK) ? LED_OK : LED_ERR_HW;
}

LedStatus led_driver_toggle(LedId led)
{
    if ((unsigned)led >= (unsigned)LED_COUNT) {
        return LED_ERR_PARAM;
    }
    return (hal_gpio_toggle(s_led_pins[led]) == HAL_OK) ? LED_OK : LED_ERR_HW;
}

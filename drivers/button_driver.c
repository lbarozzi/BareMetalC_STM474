/*
 * button_driver.c -- vedi button_driver.h.
 * Livello: Drivers (usa solo la HAL).
 */
#include "button_driver.h"
#include "hal_gpio.h"

typedef struct {
    GpioPin   pin;
    GpioMode  mode;
    GpioState pressed_level;
} ButtonHw;

/* B1 su PC13. Sulla Nucleo-G474RE (MB1367) il pulsante porta PC13 a VDD e ha
   un pull-down esterno: premuto = livello ALTO. Verificare sullo schema della
   propria scheda: su altre Nucleo e' attivo basso. */
static const ButtonHw s_buttons[BUTTON_COUNT] = {
    [BUTTON_USER] = { GPIO_PIN(GPIO_PORT_C, 13), GPIO_MODE_INPUT, GPIO_PIN_HIGH },
};

ButtonStatus button_driver_init(void)
{
    for (int i = 0; i < (int)BUTTON_COUNT; i++) {
        if (hal_gpio_init(s_buttons[i].pin, s_buttons[i].mode) != HAL_OK) {
            return BUTTON_ERR_HW;
        }
    }
    return BUTTON_OK;
}

bool button_driver_is_pressed(ButtonId button)
{
    if ((unsigned)button >= (unsigned)BUTTON_COUNT) {
        return false;
    }
    return hal_gpio_read(s_buttons[button].pin) == s_buttons[button].pressed_level;
}

/*
 * hal_gpio_internal.h -- USO INTERNO della HAL (hal_gpio.c <-> hal_i2c.c, ...).
 *
 * PASSO 19: "alternate function" e' un concetto STM32: un pin viene ceduto a
 * una periferica (qui I2C1). Le periferiche della HAL ne hanno bisogno,
 * i driver e l'applicazione no: per questo non sta in hal_gpio.h.
 */
#ifndef HAL_GPIO_INTERNAL_H
#define HAL_GPIO_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_gpio.h"

/** Cede il pin alla periferica `af` (0..15, tabella AF del datasheet). */
HalStatus hal_gpio_init_alternate(GpioPin pin, uint8_t af, bool open_drain, bool pull_up);

#endif /* HAL_GPIO_INTERNAL_H */

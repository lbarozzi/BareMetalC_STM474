/*
 * hal_gpio_stm32.h -- estensioni GPIO PRIVATE dell'implementazione STM32.
 * Livello: HAL, ma visibile solo agli altri file di hal/stm32/
 * (es. hal_i2c_stm32.c deve mettere i pin in "alternate function").
 * I driver NON lo includono: non e' nella loro include path.
 */
#ifndef HAL_GPIO_STM32_H
#define HAL_GPIO_STM32_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_gpio.h"

/** Configura il pin in alternate function `af` (0..15). */
HalStatus hal_gpio_stm32_init_af(GpioPin pin, uint8_t af, bool open_drain, bool pull_up);

#endif /* HAL_GPIO_STM32_H */

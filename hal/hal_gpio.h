/*
 * hal_gpio.h -- uscite digitali.
 * Livello: HAL (guida par. 9.3 e 20.1).
 *
 * PASSO 02: un pin si identifica con un numero 0xPPNN
 *           (PP = porta: 01 = A, 02 = B, 03 = C; NN = numero del pin),
 *           come nell'esempio della guida al par. 20.1.
 * PASSO 08: le funzioni restituiscono un esito (pin inesistente -> HAL_ERR_PARAM).
 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>
#include "hal_common.h"

typedef enum { GPIO_PIN_LOW = 0, GPIO_PIN_HIGH } GpioState;
typedef uint16_t GpioPin;

/* Pin usati dalla scheda */
#define PIN_STATUS_LED   0x0105u   /* Port A, Pin 5: LD2 verde della Nucleo */

/** Configura il pin come uscita push-pull (abilita anche il clock della porta). */
HalStatus hal_gpio_init_output(GpioPin pin);

/** Porta l'uscita a livello alto o basso. */
HalStatus hal_gpio_write(GpioPin pin, GpioState state);

#endif /* HAL_GPIO_H */

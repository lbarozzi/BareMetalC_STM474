/*
 * hal_gpio.h -- astrazione dei pin digitali/analogici.
 * Livello: HAL (interfaccia comune: identica per STM32 e per il mock dei test).
 *
 * Un pin si identifica con GPIO_PIN(porta, numero), es. GPIO_PIN(GPIO_PORT_A, 5).
 * Chi usa questa API non sa nulla di MODER/BSRR/IDR.
 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>
#include "hal_common.h"

typedef enum { GPIO_PIN_LOW = 0, GPIO_PIN_HIGH } GpioState;

typedef enum {
    GPIO_MODE_INPUT,            /**< ingresso digitale senza pull */
    GPIO_MODE_INPUT_PULLUP,     /**< ingresso digitale con pull-up interno */
    GPIO_MODE_INPUT_PULLDOWN,   /**< ingresso digitale con pull-down interno */
    GPIO_MODE_OUTPUT,           /**< uscita push-pull */
    GPIO_MODE_ANALOG,           /**< ingresso analogico (ADC) */
} GpioMode;

typedef enum {
    GPIO_PORT_A = 0, GPIO_PORT_B, GPIO_PORT_C, GPIO_PORT_D,
    GPIO_PORT_E, GPIO_PORT_F, GPIO_PORT_G,
    GPIO_PORT_COUNT
} GpioPort;

/** Identificativo di pin: byte alto = porta, byte basso = numero (0..15). */
typedef uint16_t GpioPin;

#define GPIO_PIN(port, num)   ((GpioPin)(((uint16_t)(port) << 8) | (uint16_t)(num)))
#define GPIO_PIN_PORT(pin)    ((uint8_t)((pin) >> 8))
#define GPIO_PIN_NUM(pin)     ((uint8_t)((pin) & 0xFFu))

/** Configura il pin (abilita anche il clock della porta). */
HalStatus hal_gpio_init(GpioPin pin, GpioMode mode);

/** Scrive un'uscita in modo atomico (nessun read-modify-write). */
HalStatus hal_gpio_write(GpioPin pin, GpioState state);

/** Inverte un'uscita in modo atomico. */
HalStatus hal_gpio_toggle(GpioPin pin);

/** Legge il livello del pin. Pin non valido -> GPIO_PIN_LOW. */
GpioState hal_gpio_read(GpioPin pin);

#endif /* HAL_GPIO_H */

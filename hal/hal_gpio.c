/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: MODER modificato solo sui 2 bit del pin [NO-07], BSRR [NO-11].
 * PASSO 05: porte e registri con i nomi CMSIS [NO-02].
 * PASSO 08: pin non validi rifiutati con HAL_ERR_PARAM invece di scrivere chissa' dove.
 * PASSO 17: ingressi.
 */
#include "hal_gpio.h"
#include "stm32g4xx.h"

#define MODER_INPUT   0u      /* valore a 2 bit: 00 = ingresso */
#define MODER_OUTPUT  1u      /* valore a 2 bit: 01 = uscita */

/* Indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC (codifica 0xPPNN di hal_gpio.h) */
static GPIO_TypeDef *const ports[4] = { 0, GPIOA, GPIOB, GPIOC };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

static int pin_is_valid(GpioPin pin)
{
    return pin_port(pin) >= 1u && pin_port(pin) <= 3u && pin_num(pin) <= 15u;
}

HalStatus hal_gpio_init_output(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    /* GPIOAEN e' il bit 0, GPIOBEN il bit 1, ... */
    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->OTYPER &= ~(1u << pin_num(pin));                       /* push-pull */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_OUTPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_write(GpioPin pin, GpioState state)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);
    port->BSRR = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
    return HAL_OK;
}

HalStatus hal_gpio_init_input(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->PUPDR &= ~(3u << shift);                               /* niente pull-up/pull-down */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_INPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_read(GpioPin pin, GpioState *out_state)
{
    if (!pin_is_valid(pin) || out_state == 0) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    *out_state = (port->IDR & (1u << pin_num(pin))) ? GPIO_PIN_HIGH : GPIO_PIN_LOW;
    return HAL_OK;
}

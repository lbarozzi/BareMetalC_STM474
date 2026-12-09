/*
 * hal_gpio_stm32.c -- implementazione di hal_gpio.h per STM32G4.
 * Livello: HAL (unico posto, insieme agli altri hal_*_stm32.c, che tocca i registri).
 */
#include "hal_gpio.h"
#include "hal_gpio_stm32.h"
#include "stm32g4xx.h"

/* Valori dei campi a 2 bit di MODER e PUPDR (Reference Manual RM0440, par. 9.4) */
#define MODER_INPUT   0u
#define MODER_OUTPUT  1u
#define MODER_AF      2u
#define MODER_ANALOG  3u
#define PUPDR_NONE    0u
#define PUPDR_UP      1u
#define PUPDR_DOWN    2u

static GPIO_TypeDef *const s_ports[GPIO_PORT_COUNT] = {
    GPIOA, GPIOB, GPIOC, GPIOD, GPIOE, GPIOF, GPIOG,
};

/* Traduce il pin astratto nella porta fisica. NULL se il pin non esiste. */
static GPIO_TypeDef *pin_to_port(GpioPin pin)
{
    uint8_t port = GPIO_PIN_PORT(pin);
    if (port >= (uint8_t)GPIO_PORT_COUNT || GPIO_PIN_NUM(pin) > 15u) {
        return 0;
    }
    return s_ports[port];
}

static void enable_port_clock(GpioPin pin)
{
    RCC->AHB2ENR |= (1uL << (RCC_AHB2ENR_GPIOAEN_Pos + GPIO_PIN_PORT(pin)));
    (void)RCC->AHB2ENR;   /* lettura di ritorno: attende che il clock sia attivo */
}

/* Scrive un campo di 2 bit (MODER, PUPDR, ...) senza toccare gli altri pin [NO-07]. */
static void set_field2(volatile uint32_t *reg, uint8_t num, uint32_t value)
{
    uint32_t shift = 2u * num;
    *reg = (*reg & ~(3uL << shift)) | ((value & 3uL) << shift);
}

HalStatus hal_gpio_init(GpioPin pin, GpioMode mode)
{
    GPIO_TypeDef *port = pin_to_port(pin);
    if (port == 0) {
        return HAL_ERR_PARAM;
    }
    uint8_t num = GPIO_PIN_NUM(pin);
    enable_port_clock(pin);

    uint32_t moder = MODER_INPUT;
    uint32_t pupdr = PUPDR_NONE;
    switch (mode) {
    case GPIO_MODE_INPUT:          break;
    case GPIO_MODE_INPUT_PULLUP:   pupdr = PUPDR_UP;   break;
    case GPIO_MODE_INPUT_PULLDOWN: pupdr = PUPDR_DOWN; break;
    case GPIO_MODE_OUTPUT:         moder = MODER_OUTPUT; break;
    case GPIO_MODE_ANALOG:         moder = MODER_ANALOG; break;
    default:                       return HAL_ERR_PARAM;
    }

    port->OTYPER &= ~(1uL << num);           /* push-pull */
    set_field2(&port->PUPDR, num, pupdr);
    set_field2(&port->MODER, num, moder);
    return HAL_OK;
}

HalStatus hal_gpio_stm32_init_af(GpioPin pin, uint8_t af, bool open_drain, bool pull_up)
{
    GPIO_TypeDef *port = pin_to_port(pin);
    if (port == 0 || af > 15u) {
        return HAL_ERR_PARAM;
    }
    uint8_t num = GPIO_PIN_NUM(pin);
    enable_port_clock(pin);

    /* AFR[0] = pin 0..7, AFR[1] = pin 8..15; 4 bit per pin */
    uint32_t idx   = num / 8u;
    uint32_t shift = 4u * (num % 8u);
    port->AFR[idx] = (port->AFR[idx] & ~(0xFuL << shift)) | ((uint32_t)af << shift);

    if (open_drain) {
        port->OTYPER |= (1uL << num);
    } else {
        port->OTYPER &= ~(1uL << num);
    }
    set_field2(&port->OSPEEDR, num, 1u);     /* velocita' media: basta per 400 kHz */
    set_field2(&port->PUPDR, num, pull_up ? PUPDR_UP : PUPDR_NONE);
    set_field2(&port->MODER, num, MODER_AF);
    return HAL_OK;
}

HalStatus hal_gpio_write(GpioPin pin, GpioState state)
{
    GPIO_TypeDef *port = pin_to_port(pin);
    if (port == 0) {
        return HAL_ERR_PARAM;
    }
    uint32_t mask = 1uL << GPIO_PIN_NUM(pin);
    /* BSRR: scrittura atomica, i 16 bit bassi accendono, quelli alti spengono [NO-11] */
    port->BSRR = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
    return HAL_OK;
}

HalStatus hal_gpio_toggle(GpioPin pin)
{
    GPIO_TypeDef *port = pin_to_port(pin);
    if (port == 0) {
        return HAL_ERR_PARAM;
    }
    uint32_t mask = 1uL << GPIO_PIN_NUM(pin);
    /* Si legge ODR ma si scrive BSRR: gli altri pin della porta non vengono toccati */
    port->BSRR = (port->ODR & mask) ? (mask << 16) : mask;
    return HAL_OK;
}

GpioState hal_gpio_read(GpioPin pin)
{
    GPIO_TypeDef *port = pin_to_port(pin);
    if (port == 0) {
        return GPIO_PIN_LOW;
    }
    return (port->IDR & (1uL << GPIO_PIN_NUM(pin))) ? GPIO_PIN_HIGH : GPIO_PIN_LOW;
}

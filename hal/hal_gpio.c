/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: oltre a spostare il codice, qui correggiamo due difetti,
 * e main.c non se ne accorge nemmeno:
 *   [NO-07] MODER: si modificano solo i 2 bit del pin, non tutta la porta
 *   [NO-11] uscita scritta con BSRR (atomico) invece di ODR ^= (read-modify-write)
 */
#include "hal_gpio.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR     REG(0x4002104C)
#define GPIO_MODER(b)   REG((b) + 0x00u)
#define GPIO_OTYPER(b)  REG((b) + 0x04u)
#define GPIO_BSRR(b)    REG((b) + 0x18u)

#define MODER_OUTPUT    1u      /* valore a 2 bit: 01 = uscita */

/* Indirizzo base della porta: indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC */
static const uint32_t port_base[4] = { 0u, 0x48000000u, 0x48000400u, 0x48000800u };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

void hal_gpio_init_output(GpioPin pin)
{
    uint32_t base  = port_base[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    RCC_AHB2ENR |= (1u << (pin_port(pin) - 1u));            /* clock della porta */

    GPIO_OTYPER(base) &= ~(1u << pin_num(pin));             /* push-pull */
    GPIO_MODER(base) = (GPIO_MODER(base) & ~(3u << shift))  /* azzera SOLO i 2 bit del pin... */
                     | (MODER_OUTPUT << shift);             /* ...e li imposta a "uscita" [NO-07] */
}

void hal_gpio_write(GpioPin pin, GpioState state)
{
    uint32_t base = port_base[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);

    /* BSRR: i 16 bit bassi accendono, quelli alti spengono. Una sola scrittura,
       nessuna lettura: gli altri pin della porta non vengono toccati [NO-11] */
    GPIO_BSRR(base) = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
}

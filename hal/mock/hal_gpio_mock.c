/*
 * hal_gpio_mock.c -- implementazione di hal_gpio.h per i test su PC.
 * Stesso header di hal_gpio_stm32.c: i driver non si accorgono della differenza.
 */
#include "hal_gpio.h"
#include "hal_gpio_mock.h"

#define PINS_PER_PORT 16u

typedef struct {
    GpioState level;
    GpioMode  mode;
    bool      configured;
    unsigned  edges;
} MockPin;

static MockPin s_pins[GPIO_PORT_COUNT][PINS_PER_PORT];

static MockPin *find(GpioPin pin)
{
    if (GPIO_PIN_PORT(pin) >= (uint8_t)GPIO_PORT_COUNT || GPIO_PIN_NUM(pin) >= PINS_PER_PORT) {
        return 0;
    }
    return &s_pins[GPIO_PIN_PORT(pin)][GPIO_PIN_NUM(pin)];
}

static void set_level(MockPin *p, GpioState state)
{
    if (p->level != state) {
        p->edges++;
    }
    p->level = state;
}

/* ── API hal_gpio.h ── */

HalStatus hal_gpio_init(GpioPin pin, GpioMode mode)
{
    MockPin *p = find(pin);
    if (p == 0) return HAL_ERR_PARAM;
    p->mode = mode;
    p->configured = true;
    return HAL_OK;
}

HalStatus hal_gpio_write(GpioPin pin, GpioState state)
{
    MockPin *p = find(pin);
    if (p == 0) return HAL_ERR_PARAM;
    set_level(p, state);
    return HAL_OK;
}

HalStatus hal_gpio_toggle(GpioPin pin)
{
    MockPin *p = find(pin);
    if (p == 0) return HAL_ERR_PARAM;
    set_level(p, (p->level == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH);
    return HAL_OK;
}

GpioState hal_gpio_read(GpioPin pin)
{
    MockPin *p = find(pin);
    return (p == 0) ? GPIO_PIN_LOW : p->level;
}

/* ── Comandi per i test ── */

void hal_gpio_mock_reset(void)
{
    for (unsigned port = 0; port < (unsigned)GPIO_PORT_COUNT; port++) {
        for (unsigned n = 0; n < PINS_PER_PORT; n++) {
            s_pins[port][n] = (MockPin){ .level = GPIO_PIN_LOW, .mode = GPIO_MODE_INPUT };
        }
    }
}

void hal_gpio_mock_set_input(GpioPin pin, GpioState state)
{
    MockPin *p = find(pin);
    if (p != 0) p->level = state;
}

GpioState hal_gpio_mock_read_output(GpioPin pin) { return hal_gpio_read(pin); }

bool hal_gpio_mock_is_configured(GpioPin pin)
{
    MockPin *p = find(pin);
    return (p != 0) && p->configured;
}

GpioMode hal_gpio_mock_get_mode(GpioPin pin)
{
    MockPin *p = find(pin);
    return (p == 0) ? GPIO_MODE_INPUT : p->mode;
}

unsigned hal_gpio_mock_edge_count(GpioPin pin)
{
    MockPin *p = find(pin);
    return (p == 0) ? 0u : p->edges;
}

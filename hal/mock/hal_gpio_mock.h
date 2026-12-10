/*
 * hal_gpio_mock.h -- comandi per i TEST: impostare ingressi e leggere uscite
 * della finta GPIO. Esiste solo nella build per PC (guida par. 20.3).
 */
#ifndef HAL_GPIO_MOCK_H
#define HAL_GPIO_MOCK_H

#include <stdbool.h>
#include "hal_gpio.h"

/** Tutti i pin a LOW, non configurati. Chiamare all'inizio di ogni test. */
void hal_gpio_mock_reset(void);

/** Simula un livello sull'ingresso (es. pulsante premuto). */
void hal_gpio_mock_set_input(GpioPin pin, GpioState state);

/** Livello attualmente scritto su un'uscita. */
GpioState hal_gpio_mock_read_output(GpioPin pin);

/** true se hal_gpio_init() e' stata chiamata su quel pin. */
bool hal_gpio_mock_is_configured(GpioPin pin);

/** Modo con cui e' stato configurato il pin. */
GpioMode hal_gpio_mock_get_mode(GpioPin pin);

/** Quante volte il pin ha cambiato livello per write/toggle. */
unsigned hal_gpio_mock_edge_count(GpioPin pin);

#endif /* HAL_GPIO_MOCK_H */

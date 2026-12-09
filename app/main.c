/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 2 del Lab 4: tutti gli accessi ai registri sono spariti da qui e
 * vivono nella HAL (hal/stm32/). main.c non include piu' stm32g4xx.h.
 *
 * Ancora da sistemare:
 *   - main.c chiama direttamente la HAL (Application -> HAL e' vietato, guida par. 10.1)
 *     e conosce pin e canali fisici                                       -> passo 3 (driver)
 *   - il loop e' ancora bloccante [NO-09], nessun filtro [NO-10]          -> passo 3
 *   - nessun watchdog [NO-12], nessuna gestione dei fault [NO-04]          -> passo 4
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_gpio.h"
#include "hal_adc.h"

#define PIN_LED_LD2    GPIO_PIN(GPIO_PORT_A, 5)   /* LED verde della Nucleo */
#define PIN_POT        GPIO_PIN(GPIO_PORT_A, 0)   /* connettore Arduino A0 */
#define ADC_CH_POT     1u                         /* PA0 = ADC1_IN1 */

int main(void)
{
    hal_system_init();                     /* clock dichiarato: HSI16 [NO-06] */
    hal_timer_init();                      /* SysTick 1 ms al posto del ciclo vuoto [NO-05] */
    hal_gpio_init(PIN_LED_LD2, GPIO_MODE_OUTPUT);   /* tocca solo PA5 [NO-07] */
    hal_gpio_init(PIN_POT, GPIO_MODE_ANALOG);
    hal_adc_init();                        /* con timeout [NO-08]... ma l'esito e' ignorato! */

    while (1) {
        uint16_t valore = 0;               /* variabili locali, non globali [NO-03] */
        (void)hal_adc_read(ADC_CH_POT, &valore);

        uint32_t ritardo = valore / 2u + 150u;

        hal_gpio_toggle(PIN_LED_LD2);      /* scrittura atomica via BSRR [NO-11] */
        hal_timer_delay_ms(ritardo);       /* tempo vero, CPU in sleep... ma ancora bloccante [NO-09] */
    }
}

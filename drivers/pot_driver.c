/*
 * pot_driver.c -- vedi pot_driver.h.
 * Livello: Drivers (usa solo la HAL).
 */
#include "pot_driver.h"
#include "hal_gpio.h"
#include "hal_adc.h"

#define POT_PIN         GPIO_PIN(GPIO_PORT_A, 0)   /* Arduino A0 */
#define POT_ADC_CHANNEL 1u                         /* PA0 = ADC1_IN1 (datasheet, tabella pin) */

PotStatus pot_driver_init(void)
{
    if (hal_gpio_init(POT_PIN, GPIO_MODE_ANALOG) != HAL_OK) {
        return POT_ERR_HW;
    }
    return (hal_adc_init() == HAL_OK) ? POT_OK : POT_ERR_HW;
}

PotStatus pot_driver_read_raw(uint16_t *out_raw)
{
    if (out_raw == 0) {
        return POT_ERR_PARAM;
    }
    return (hal_adc_read(POT_ADC_CHANNEL, out_raw) == HAL_OK) ? POT_OK : POT_ERR_HW;
}

/*
 * pot_driver.c -- implementazione di pot_driver.h con la HAL ADC.
 * Livello: Drivers.
 */
#include "pot_driver.h"
#include "hal_adc.h"

HalStatus pot_init(void)
{
    return hal_adc_init();
}

HalStatus pot_read_raw(uint16_t *out_value)
{
    return hal_adc_read_an0(out_value);
}

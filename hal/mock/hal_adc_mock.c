/*
 * hal_adc_mock.c -- implementazione di hal_adc.h per i test su PC.
 */
#include "hal_adc.h"
#include "hal_adc_mock.h"

#define MOCK_ADC_CHANNELS 19u

static uint16_t s_values[MOCK_ADC_CHANNELS];
static bool     s_fail;
static bool     s_init_fail;
static bool     s_initialised;
static unsigned s_reads;

HalStatus hal_adc_init(void)
{
    s_initialised = !s_init_fail;
    return s_init_fail ? HAL_ERR_TIMEOUT : HAL_OK;
}

HalStatus hal_adc_read(uint8_t channel, uint16_t *out_value)
{
    if (out_value == 0 || channel >= MOCK_ADC_CHANNELS) return HAL_ERR_PARAM;
    if (!s_initialised) return HAL_ERR_BUS;
    s_reads++;
    if (s_fail) return HAL_ERR_TIMEOUT;
    *out_value = s_values[channel];
    return HAL_OK;
}

void hal_adc_mock_reset(void)
{
    for (unsigned i = 0; i < MOCK_ADC_CHANNELS; i++) s_values[i] = 0u;
    s_fail = false;
    s_init_fail = false;
    s_initialised = false;
    s_reads = 0u;
}

void hal_adc_mock_set_value(uint8_t channel, uint16_t value)
{
    if (channel < MOCK_ADC_CHANNELS) s_values[channel] = value;
}

void hal_adc_mock_set_fail(bool fail)      { s_fail = fail; }
void hal_adc_mock_set_init_fail(bool fail) { s_init_fail = fail; }
unsigned hal_adc_mock_read_count(void)     { return s_reads; }

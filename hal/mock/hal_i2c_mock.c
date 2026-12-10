/*
 * hal_i2c_mock.c -- implementazione di hal_i2c.h per i test su PC.
 */
#include "hal_i2c.h"
#include "hal_i2c_mock.h"

#define MAX_DEVICES 4u

static uint8_t         s_devices[MAX_DEVICES];
static unsigned        s_device_count;
static bool            s_initialised;
static bool            s_fail;
static unsigned        s_count;
static HalI2cMockWrite s_log[HAL_I2C_MOCK_MAX_LOG];

static bool present(uint8_t addr7)
{
    for (unsigned i = 0; i < s_device_count; i++) {
        if (s_devices[i] == addr7) return true;
    }
    return false;
}

HalStatus hal_i2c_init(const I2cConfig *cfg)
{
    if (cfg == 0 || cfg->bus >= HAL_I2C_BUS_COUNT) return HAL_ERR_PARAM;
    if (cfg->speed_hz != 100000u && cfg->speed_hz != 400000u) return HAL_ERR_PARAM;
    s_initialised = true;
    return HAL_OK;
}

bool hal_i2c_probe(HalI2cBus bus, uint8_t addr7)
{
    return s_initialised && bus < HAL_I2C_BUS_COUNT && !s_fail && present(addr7);
}

HalStatus hal_i2c_write(HalI2cBus bus, uint8_t addr7, const uint8_t *data, uint16_t len)
{
    if (bus >= HAL_I2C_BUS_COUNT || data == 0 || len == 0u || len > 255u) return HAL_ERR_PARAM;
    if (!s_initialised) return HAL_ERR_BUS;
    if (s_fail || !present(addr7)) return HAL_ERR_NACK;

    if (s_count < HAL_I2C_MOCK_MAX_LOG) {
        HalI2cMockWrite *w = &s_log[s_count];
        w->addr7 = addr7;
        w->len = len;
        for (uint16_t i = 0; i < len; i++) w->data[i] = data[i];
    }
    s_count++;
    return HAL_OK;
}

void hal_i2c_mock_reset(void)
{
    s_device_count = 0u;
    s_initialised = false;
    s_fail = false;
    s_count = 0u;
}

void hal_i2c_mock_add_device(uint8_t addr7)
{
    if (s_device_count < MAX_DEVICES) s_devices[s_device_count++] = addr7;
}

void hal_i2c_mock_set_fail(bool fail) { s_fail = fail; }
unsigned hal_i2c_mock_write_count(void) { return s_count; }

const HalI2cMockWrite *hal_i2c_mock_get_write(unsigned i)
{
    return (i < s_count && i < HAL_I2C_MOCK_MAX_LOG) ? &s_log[i] : 0;
}

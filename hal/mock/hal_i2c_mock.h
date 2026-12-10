/*
 * hal_i2c_mock.h -- comandi per i TEST: registra le scritture I2C e simula
 * dispositivi presenti/assenti.
 */
#ifndef HAL_I2C_MOCK_H
#define HAL_I2C_MOCK_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_i2c.h"

#define HAL_I2C_MOCK_MAX_LEN   256u
#define HAL_I2C_MOCK_MAX_LOG   64u

typedef struct {
    uint8_t  addr7;
    uint16_t len;
    uint8_t  data[HAL_I2C_MOCK_MAX_LEN];
} HalI2cMockWrite;

void hal_i2c_mock_reset(void);

/** Dichiara che all'indirizzo `addr7` c'e' un dispositivo che risponde. */
void hal_i2c_mock_add_device(uint8_t addr7);

/** Fa fallire tutte le scritture successive con HAL_ERR_NACK (dispositivo staccato). */
void hal_i2c_mock_set_fail(bool fail);

/** Numero di scritture riuscite registrate (le piu' vecchie oltre MAX_LOG si perdono). */
unsigned hal_i2c_mock_write_count(void);

/** i-esima scrittura registrata (0 = la prima). NULL se non esiste. */
const HalI2cMockWrite *hal_i2c_mock_get_write(unsigned i);

#endif /* HAL_I2C_MOCK_H */

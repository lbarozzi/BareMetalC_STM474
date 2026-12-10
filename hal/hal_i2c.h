/*
 * hal_i2c.h -- bus I2C master, trasferimenti in scrittura bloccanti con timeout.
 * Livello: HAL (guida par. 21: stessa idea di hal_spi.h / hal_uart.h).
 *
 * PASSO 19: solo scrittura (al display non serve altro) e probe.
 */
#ifndef HAL_I2C_H
#define HAL_I2C_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

typedef enum {
    HAL_I2C_BUS_1 = 0,   /**< Nucleo-G474RE: I2C1 su PB8 (SCL, Arduino D15) e PB9 (SDA, Arduino D14) */
    HAL_I2C_BUS_COUNT
} HalI2cBus;

/** Configurazione con campi nominati (guida par. 21.3). */
typedef struct {
    HalI2cBus bus;
    uint32_t  speed_hz;      /**< 100000 (standard) oppure 400000 (fast) */
} I2cConfig;

HalStatus hal_i2c_init(const I2cConfig *cfg);

/** true se un dispositivo risponde (ACK) all'indirizzo a 7 bit `addr7`. */
bool hal_i2c_probe(HalI2cBus bus, uint8_t addr7);

/**
 * Scrive `len` byte (1..255) al dispositivo `addr7`: START, indirizzo, dati, STOP.
 * HAL_ERR_NACK se il dispositivo non risponde, HAL_ERR_TIMEOUT se il bus e' bloccato.
 */
HalStatus hal_i2c_write(HalI2cBus bus, uint8_t addr7, const uint8_t *data, uint16_t len);

#endif /* HAL_I2C_H */

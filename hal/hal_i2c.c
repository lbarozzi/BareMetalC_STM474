/*
 * hal_i2c.c -- I2C1 dello STM32G474 in modalita' master, polling con timeout.
 * Livello: HAL.
 * Richiede hal_timer_init() gia' eseguita (i timeout usano il tick).
 *
 * PASSO 19: ogni attesa ha un timeout e ogni NACK viene riportato: un display
 * staccato non deve mai bloccare il lampeggio del LED.
 */
#include "hal_i2c.h"
#include "hal_timer.h"
#include "hal_gpio_internal.h"
#include "stm32g4xx.h"

#define I2C_TIMEOUT_MS   10u
#define I2C1_AF          4u                       /* PB8/PB9 -> AF4 = I2C1 (datasheet, tabella AF) */
#define PIN_I2C1_SCL     0x0208u                  /* PB8 = Arduino D15 */
#define PIN_I2C1_SDA     0x0209u                  /* PB9 = Arduino D14 */

/* TIMINGR per I2CCLK = 16 MHz (RM0440, "Examples of timing settings"):
   valori calcolati da ST, non a occhio. Se cambia il clock vanno ricalcolati (CubeMX). */
#define TIMINGR_16MHZ_100KHZ  0x30420F13u
#define TIMINGR_16MHZ_400KHZ  0x10320309u

static I2C_TypeDef *bus_regs(HalI2cBus bus)
{
    return (bus == HAL_I2C_BUS_1) ? I2C1 : 0;
}

/* Attende un bit di ISR; se arriva un NACK si interrompe subito */
static HalStatus wait_isr(I2C_TypeDef *i2c, uint32_t flag)
{
    uint32_t start = hal_timer_get_ms();
    while ((i2c->ISR & flag) == 0u) {
        if ((i2c->ISR & I2C_ISR_NACKF) != 0u) {
            return HAL_ERR_NACK;
        }
        if ((hal_timer_get_ms() - start) > I2C_TIMEOUT_MS) {
            return HAL_ERR_TIMEOUT;
        }
    }
    return HAL_OK;
}

/* Chiude la transazione: aspetta lo STOP automatico e pulisce i flag */
static HalStatus finish(I2C_TypeDef *i2c, HalStatus status)
{
    uint32_t start = hal_timer_get_ms();
    while ((i2c->ISR & I2C_ISR_STOPF) == 0u) {
        if ((hal_timer_get_ms() - start) > I2C_TIMEOUT_MS) {
            status = HAL_ERR_TIMEOUT;
            break;
        }
    }
    if ((i2c->ISR & I2C_ISR_NACKF) != 0u && status == HAL_OK) {
        status = HAL_ERR_NACK;
    }
    i2c->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    i2c->CR2 = 0u;
    return status;
}

static HalStatus start_write(I2C_TypeDef *i2c, uint8_t addr7, uint16_t len)
{
    uint32_t start = hal_timer_get_ms();
    while ((i2c->ISR & I2C_ISR_BUSY) != 0u) {
        if ((hal_timer_get_ms() - start) > I2C_TIMEOUT_MS) {
            return HAL_ERR_TIMEOUT;               /* bus bloccato (es. SDA tenuto basso) */
        }
    }
    i2c->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    /* SADD = indirizzo << 1 (modo 7 bit), RD_WRN = 0 (scrittura), STOP automatico a fine conteggio */
    i2c->CR2 = ((uint32_t)addr7 << 1)
             | ((uint32_t)len << I2C_CR2_NBYTES_Pos)
             | I2C_CR2_AUTOEND
             | I2C_CR2_START;
    return HAL_OK;
}

HalStatus hal_i2c_init(const I2cConfig *cfg)
{
    if (cfg == 0 || bus_regs(cfg->bus) == 0) {
        return HAL_ERR_PARAM;
    }
    uint32_t timing;
    if (cfg->speed_hz == 100000u)      timing = TIMINGR_16MHZ_100KHZ;
    else if (cfg->speed_hz == 400000u) timing = TIMINGR_16MHZ_400KHZ;
    else                               return HAL_ERR_PARAM;

    /* Pin in alternate function, open-drain (obbligatorio per I2C), pull-up interni
       come rinforzo: i moduli OLED hanno di solito gia' i loro pull-up da 4.7-10 kOhm */
    if (hal_gpio_init_alternate(PIN_I2C1_SCL, I2C1_AF, true, true) != HAL_OK ||
        hal_gpio_init_alternate(PIN_I2C1_SDA, I2C1_AF, true, true) != HAL_OK) {
        return HAL_ERR_PARAM;
    }

    RCC->CCIPR &= ~RCC_CCIPR_I2C1SEL;            /* I2C1SEL = 00: clock = PCLK1 = 16 MHz */
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;
    (void)RCC->APB1ENR1;

    I2C1->CR1 &= ~I2C_CR1_PE;                    /* TIMINGR si scrive solo a periferica spenta */
    I2C1->TIMINGR = timing;
    I2C1->CR1 |= I2C_CR1_PE;
    return HAL_OK;
}

bool hal_i2c_probe(HalI2cBus bus, uint8_t addr7)
{
    I2C_TypeDef *i2c = bus_regs(bus);
    if (i2c == 0 || (i2c->CR1 & I2C_CR1_PE) == 0u) {
        return false;
    }
    if (start_write(i2c, addr7, 0u) != HAL_OK) {   /* 0 byte: solo indirizzo + STOP */
        return false;
    }
    return finish(i2c, HAL_OK) == HAL_OK;
}

HalStatus hal_i2c_write(HalI2cBus bus, uint8_t addr7, const uint8_t *data, uint16_t len)
{
    I2C_TypeDef *i2c = bus_regs(bus);
    if (i2c == 0 || data == 0 || len == 0u || len > 255u) {
        return HAL_ERR_PARAM;
    }
    if ((i2c->CR1 & I2C_CR1_PE) == 0u) {
        return HAL_ERR_BUS;
    }
    HalStatus st = start_write(i2c, addr7, len);
    if (st != HAL_OK) {
        return st;
    }
    for (uint16_t i = 0; i < len; i++) {
        st = wait_isr(i2c, I2C_ISR_TXIS);          /* TXIS: pronto per il prossimo byte */
        if (st != HAL_OK) {
            break;
        }
        i2c->TXDR = data[i];
    }
    return finish(i2c, st);
}

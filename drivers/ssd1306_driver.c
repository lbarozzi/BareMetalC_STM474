/*
 * ssd1306_driver.c -- vedi ssd1306_driver.h.
 * Livello: Drivers (usa solo la HAL).
 * Riferimento: datasheet SSD1306 (Solomon Systech), par. 8.1.5 (I2C) e 10 (comandi).
 */
#include "ssd1306_driver.h"
#include "hal_i2c.h"

#define DISPLAY_BUS        HAL_I2C_BUS_1
#define DISPLAY_SPEED_HZ   400000u

/* Primo byte di ogni trasferimento I2C ("control byte"): dice al controller
   se i byte che seguono sono comandi o dati per la RAM video */
#define CTRL_COMMANDS      0x00u
#define CTRL_DATA          0x40u

/* Comandi usati (datasheet par. 10) */
#define CMD_DISPLAY_OFF        0xAEu
#define CMD_DISPLAY_ON         0xAFu
#define CMD_SET_CLOCK_DIV      0xD5u
#define CMD_SET_MULTIPLEX      0xA8u
#define CMD_SET_OFFSET         0xD3u
#define CMD_SET_START_LINE     0x40u
#define CMD_CHARGE_PUMP        0x8Du
#define CMD_MEMORY_MODE        0x20u
#define CMD_SEG_REMAP          0xA1u   /* colonna 127 a sinistra: immagine non specchiata */
#define CMD_COM_SCAN_DEC       0xC8u   /* righe dal basso: immagine non capovolta */
#define CMD_SET_COM_PINS       0xDAu
#define CMD_SET_CONTRAST       0x81u
#define CMD_SET_PRECHARGE      0xD9u
#define CMD_SET_VCOM_DESELECT  0xDBu
#define CMD_RESUME_RAM         0xA4u
#define CMD_NORMAL_DISPLAY     0xA6u
#define CMD_SCROLL_OFF         0x2Eu
#define CMD_COLUMN_ADDR        0x21u
#define CMD_PAGE_ADDR          0x22u

static uint8_t s_addr;   /* 0 = display non disponibile */

static const uint8_t k_init_sequence[] = {
    CTRL_COMMANDS,
    CMD_DISPLAY_OFF,
    CMD_SET_CLOCK_DIV,     0x80u,   /* valore di reset consigliato */
    CMD_SET_MULTIPLEX,     0x3Fu,   /* 64 righe */
    CMD_SET_OFFSET,        0x00u,
    CMD_SET_START_LINE | 0x00u,
    CMD_CHARGE_PUMP,       0x14u,   /* pompa di carica interna ON: i moduli a 3.3 V ne hanno bisogno */
    CMD_MEMORY_MODE,       0x00u,   /* indirizzamento orizzontale */
    CMD_SEG_REMAP,
    CMD_COM_SCAN_DEC,
    CMD_SET_COM_PINS,      0x12u,   /* 128x64 */
    CMD_SET_CONTRAST,      0xCFu,
    CMD_SET_PRECHARGE,     0xF1u,
    CMD_SET_VCOM_DESELECT, 0x40u,
    CMD_RESUME_RAM,
    CMD_NORMAL_DISPLAY,
    CMD_SCROLL_OFF,
    CMD_DISPLAY_ON,
};

static Ssd1306Status to_status(HalStatus st)
{
    return (st == HAL_OK) ? SSD1306_OK : SSD1306_ERR_BUS;
}

Ssd1306Status ssd1306_driver_init(void)
{
    s_addr = 0u;
    const I2cConfig cfg = { .bus = DISPLAY_BUS, .speed_hz = DISPLAY_SPEED_HZ };
    if (hal_i2c_init(&cfg) != HAL_OK) {
        return SSD1306_ERR_BUS;
    }

    uint8_t addr;
    if (hal_i2c_probe(DISPLAY_BUS, SSD1306_ADDR_PRIMARY))        addr = SSD1306_ADDR_PRIMARY;
    else if (hal_i2c_probe(DISPLAY_BUS, SSD1306_ADDR_SECONDARY)) addr = SSD1306_ADDR_SECONDARY;
    else                                                          return SSD1306_ERR_NOT_FOUND;

    Ssd1306Status st = to_status(hal_i2c_write(DISPLAY_BUS, addr, k_init_sequence,
                                               (uint16_t)sizeof k_init_sequence));
    if (st == SSD1306_OK) {
        s_addr = addr;
    }
    return st;
}

uint8_t ssd1306_driver_address(void)
{
    return s_addr;
}

Ssd1306Status ssd1306_driver_write_page(uint8_t page, const uint8_t data[SSD1306_WIDTH])
{
    if (page >= SSD1306_PAGES || data == 0) {
        return SSD1306_ERR_PARAM;
    }
    if (s_addr == 0u) {
        return SSD1306_ERR_NOT_READY;
    }

    /* 1. Finestra di scrittura: colonne 0..127, solo la pagina richiesta */
    const uint8_t window[] = {
        CTRL_COMMANDS,
        CMD_COLUMN_ADDR, 0u, (uint8_t)(SSD1306_WIDTH - 1u),
        CMD_PAGE_ADDR, page, page,
    };
    Ssd1306Status st = to_status(hal_i2c_write(DISPLAY_BUS, s_addr, window, (uint16_t)sizeof window));
    if (st != SSD1306_OK) {
        return st;
    }

    /* 2. Dati: control byte + 128 colonne in un unico trasferimento */
    uint8_t buf[1u + SSD1306_WIDTH];
    buf[0] = CTRL_DATA;
    for (uint16_t i = 0; i < SSD1306_WIDTH; i++) {
        buf[1u + i] = data[i];
    }
    return to_status(hal_i2c_write(DISPLAY_BUS, s_addr, buf, (uint16_t)sizeof buf));
}

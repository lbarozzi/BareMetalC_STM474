/*
 * sh1106_driver.c -- implementazione di sh1106_driver.h con la HAL I2C.
 * Livello: Drivers.
 * Riferimento: datasheet SH1106 (Sino Wealth), par. "I2C-bus interface" e "Commands".
 *
 * L'SH1106 conosce solo l'indirizzamento a PAGINE: pagina con 0xB0+n,
 * colonna con 0x00+bassa / 0x10+alta. Non ha i comandi "finestra" 0x21/0x22
 * dell'SH1106: un driver per SH1106 su questo display mostra pixel a caso.
 */
#include "sh1106_driver.h"
#include "board.h"
#include "hal_i2c.h"

/* Primo byte di ogni trasferimento I2C ("control byte"): dice al controller
   se i byte che seguono sono comandi o dati per la RAM video */
#define CTRL_COMMANDS      0x00u
#define CTRL_DATA          0x40u

/* Comandi usati */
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
#define CMD_SET_PAGE           0xB0u   /* + numero di pagina 0..7 */
#define CMD_SET_COL_LOW        0x00u   /* + 4 bit bassi della colonna */
#define CMD_SET_COL_HIGH       0x10u   /* + 4 bit alti della colonna */

static bool ready;

/* Sequenza di accensione, un comando (con eventuale argomento) per riga.
   E' la stessa di un modulo SH1106: i comandi in piu' (pompa di carica,
   modo memoria) l'SH1106 li accetta senza effetti collaterali. */
static const uint8_t init_cmds[][2] = {
    { CMD_DISPLAY_OFF,       0u    },
    { CMD_SET_CLOCK_DIV,     0x80u },  /* valore di reset consigliato */
    { CMD_SET_MULTIPLEX,     0x3Fu },  /* 64 righe */
    { CMD_SET_OFFSET,        0x00u },
    { CMD_SET_START_LINE,    0u    },
    { CMD_CHARGE_PUMP,       0x14u },  /* pompa di carica interna ON: i moduli a 3.3 V ne hanno bisogno */
    { CMD_MEMORY_MODE,       0x02u },  /* indirizzamento a pagine */
    { CMD_SEG_REMAP,         0u    },
    { CMD_COM_SCAN_DEC,      0u    },
    { CMD_SET_COM_PINS,      0x12u },  /* 128x64 */
    { CMD_SET_CONTRAST,      0x8Fu },
    { CMD_SET_PRECHARGE,     0xF1u },
    { CMD_SET_VCOM_DESELECT, 0x40u },
    { CMD_RESUME_RAM,        0u    },
    { CMD_NORMAL_DISPLAY,    0u    },
    { CMD_DISPLAY_ON,        0u    },
};

/* Comandi che vogliono un byte di argomento */
static bool has_arg(uint8_t cmd)
{
    return cmd == CMD_SET_CLOCK_DIV || cmd == CMD_SET_MULTIPLEX || cmd == CMD_SET_OFFSET ||
           cmd == CMD_CHARGE_PUMP   || cmd == CMD_MEMORY_MODE   || cmd == CMD_SET_COM_PINS ||
           cmd == CMD_SET_CONTRAST  || cmd == CMD_SET_PRECHARGE || cmd == CMD_SET_VCOM_DESELECT;
}

/* Un comando per trasferimento I2C: control byte 0x00 + comando (+ argomento) */
static HalStatus send_cmd(uint8_t cmd, uint8_t arg, bool with_arg)
{
    const uint8_t pkt[3] = { CTRL_COMMANDS, cmd, arg };
    return hal_i2c_write(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR, pkt, with_arg ? 3u : 2u);
}

HalStatus sh1106_init(void)
{
    ready = false;
    if (!hal_i2c_probe(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR)) {
        return HAL_ERR_NACK;                 /* cablaggio, alimentazione o indirizzo (0x3D?) */
    }
    HalStatus st = HAL_OK;
    for (uint32_t i = 0; i < sizeof init_cmds / sizeof init_cmds[0] && st == HAL_OK; i++) {
        st = send_cmd(init_cmds[i][0], init_cmds[i][1], has_arg(init_cmds[i][0]));
    }
    ready = (st == HAL_OK);
    return st;
}

bool sh1106_is_ready(void)
{
    return ready;
}

HalStatus sh1106_write_page(uint8_t page, const uint8_t data[SH1106_WIDTH])
{
    if (page >= SH1106_PAGES || data == 0) {
        return HAL_ERR_PARAM;
    }
    if (!ready) {
        return HAL_ERR_NOT_READY;
    }

    /* 1. Posizione di scrittura: pagina e prima colonna visibile */
    const uint8_t col = BOARD_OLED_COL_OFFSET;
    HalStatus st = send_cmd((uint8_t)(CMD_SET_PAGE | page), 0u, false);
    if (st == HAL_OK) st = send_cmd((uint8_t)(CMD_SET_COL_LOW  | (col & 0x0Fu)), 0u, false);
    if (st == HAL_OK) st = send_cmd((uint8_t)(CMD_SET_COL_HIGH | (col >> 4)),   0u, false);
    if (st != HAL_OK) {
        return st;
    }

    /* 2. Dati: control byte + 128 colonne in un unico trasferimento (~12 ms a 100 kHz) */
    uint8_t buf[1u + SH1106_WIDTH];
    buf[0] = CTRL_DATA;
    for (uint32_t i = 0; i < SH1106_WIDTH; i++) {
        buf[1u + i] = data[i];
    }
    return hal_i2c_write(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR, buf, (uint16_t)sizeof buf);
}

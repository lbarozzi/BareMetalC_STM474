/*
 * sh1106_driver.h -- display OLED 128x64 con controller SH1106 su I2C.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 20: il driver conosce SOLO il protocollo del controller (sequenza di
 * accensione, indirizzamento delle pagine). Non sa disegnare lettere: quello
 * sara' un servizio (passo 21).
 *
 * Memoria del display: 8 "pagine" orizzontali alte 8 righe; ogni byte e' una
 * colonna di 8 pixel (bit 0 = riga in alto della pagina).
 * L'SH1106 (moduli da 1.3") ha una RAM larga 132 colonne: le 128 visibili
 * partono dalla colonna BOARD_OLED_COL_OFFSET (di solito 2).
 */
#ifndef SH1106_DRIVER_H
#define SH1106_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

#define SH1106_WIDTH   128u
#define SH1106_HEIGHT   64u
#define SH1106_PAGES   (SH1106_HEIGHT / 8u)

/** Cerca il display (bus I2C gia' inizializzato) e invia la sequenza di accensione.
    HAL_ERR_NACK se il display non risponde. */
HalStatus sh1106_init(void);

/** true se sh1106_init() e' riuscita. */
bool sh1106_is_ready(void);

/** Scrive una pagina intera (128 byte) nella memoria del display. page: 0..7. */
HalStatus sh1106_write_page(uint8_t page, const uint8_t data[SH1106_WIDTH]);

#endif /* SH1106_DRIVER_H */

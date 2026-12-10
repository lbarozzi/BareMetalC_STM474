/*
 * ssd1306_driver.h -- display OLED 128x64 con controller SSD1306 su I2C.
 * Livello: Drivers.
 *
 * Il driver conosce SOLO il protocollo del controller (comandi, indirizzamento
 * delle pagine). Non sa disegnare lettere o barre: quello e' il servizio gfx.
 *
 * Organizzazione della memoria del display: 8 "pagine" orizzontali da 8 righe;
 * ogni byte e' una colonna di 8 pixel (bit 0 = riga in alto della pagina).
 */
#ifndef SSD1306_DRIVER_H
#define SSD1306_DRIVER_H

#include <stdint.h>

#define SSD1306_WIDTH        128u
#define SSD1306_HEIGHT        64u
#define SSD1306_PAGES        (SSD1306_HEIGHT / 8u)
#define SSD1306_ADDR_PRIMARY   0x3Cu   /**< indirizzo a 7 bit piu' comune (SA0 = 0) */
#define SSD1306_ADDR_SECONDARY 0x3Du   /**< alcuni moduli (SA0 = 1) */

typedef enum {
    SSD1306_OK = 0,
    SSD1306_ERR_NOT_FOUND,   /**< nessun display risponde a 0x3C/0x3D: cablaggio o alimentazione */
    SSD1306_ERR_BUS,         /**< errore durante il trasferimento */
    SSD1306_ERR_PARAM,
    SSD1306_ERR_NOT_READY,   /**< ssd1306_driver_init() non chiamata o fallita */
} Ssd1306Status;

/** Inizializza il bus I2C, cerca il display e invia la sequenza di accensione. */
Ssd1306Status ssd1306_driver_init(void);

/** Indirizzo a 7 bit del display trovato (0 se non trovato). */
uint8_t ssd1306_driver_address(void);

/** Scrive una pagina intera (128 byte) nella memoria del display. page: 0..7. */
Ssd1306Status ssd1306_driver_write_page(uint8_t page, const uint8_t data[SSD1306_WIDTH]);

#endif /* SSD1306_DRIVER_H */

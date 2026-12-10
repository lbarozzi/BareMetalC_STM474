/*
 * board.h -- dove e' collegato cosa, sulla Nucleo-G474RE.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 11: la mappa dei pin esce dalla HAL. La HAL sa pilotare "un pin";
 * QUALE pin sia il LED dipende dalla scheda, non dal microcontrollore.
 * Cambiando scheda si cambia solo questo file.
 */
#ifndef BOARD_H
#define BOARD_H

#include "hal_gpio.h"
#include "hal_i2c.h"

#define BOARD_PIN_LED   0x0105u   /* PA5: LD2 verde della Nucleo */

/* PASSO 17: B1 (pulsante blu) su PC13. Sulla Nucleo-G474RE (MB1367) il pulsante
   porta PC13 a VDD e c'e' un pull-down esterno: premuto = livello ALTO.
   VERIFICARE sullo schema della propria scheda: su altre Nucleo e' attivo basso. */
#define BOARD_PIN_BUTTON             0x030Du   /* PC13 */
#define BOARD_BUTTON_PRESSED_LEVEL   GPIO_PIN_HIGH

/* PASSO 19: display OLED 128x64 su I2C1.
   Collegamenti: VCC -> 3V3, GND -> GND, SCL -> D15 (PB8), SDA -> D14 (PB9).
   Indirizzo 0x3C (alcuni moduli 0x3D: ponticello "ADDR" sul retro). */
#define BOARD_OLED_I2C_BUS    HAL_I2C_BUS_1
#define BOARD_OLED_I2C_ADDR   0x3Cu
/* PASSO 20: modulo da 1.3" con controller SH1106. 100 kHz come il codice di
   riferimento collaudato; 400 kHz (gia' previsto in hal_i2c.c) dopo averlo provato. */
#define BOARD_OLED_I2C_HZ     100000u
/* Colonna del primo pixel visibile: la RAM dell'SH1106 e' larga 132 colonne e il
   vetro parte dalla 2. Se l'immagine e' spostata di 2 pixel, cambiare solo qui. */
#define BOARD_OLED_COL_OFFSET 2u
/* Il potenziometro e' su A0 = PA0 = ADC1_IN1: lo sa hal_adc_read_an0() */

#endif /* BOARD_H */

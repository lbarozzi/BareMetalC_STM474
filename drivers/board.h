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

#define BOARD_PIN_LED   0x0105u   /* PA5: LD2 verde della Nucleo */
/* Il potenziometro e' su A0 = PA0 = ADC1_IN1: lo sa hal_adc_read_an0() */

#endif /* BOARD_H */

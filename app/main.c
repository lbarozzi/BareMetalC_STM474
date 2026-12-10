/*
 * main.c  --  Nucleo-G474RE: lampeggio LED con periodo impostato dal potenziometro.
 *
 * PASSO 3 del Lab 4: main.c fa solo due cose (guida par. 27 e 29):
 *   1. inizializza i livelli nell'ordine giusto (dal basso verso l'alto)
 *   2. esegue il super-loop non bloccante
 * Non contiene logica, pin, canali o registri.
 */

#include "board.h"        /* Drivers */
#include "led_driver.h"   /* Drivers */
#include "pot_driver.h"   /* Drivers */
#include "blink_app.h"    /* Application */

int main(void)
{
    /* ═══ Inizializzazione (guida par. 29.1) ═══ */
    BoardStatus board_st = board_init();          /* fase 1: HAL (clock, tick) */
    LedStatus   led_st   = led_driver_init();     /* fase 2: driver */
    PotStatus   pot_st   = pot_driver_init();
    /* fase 3 (self-test) e 6 (watchdog): al passo 4 */
    blink_app_init(board_millis());               /* fase 5: applicazione */

    /* Per ora un errore di init viene solo ignorato: al passo 4 diventa lo stato FAULT */
    (void)board_st; (void)led_st; (void)pot_st;

    /* ═══ Super-loop: un giro ogni millisecondo ═══ */
    while (1) {
        blink_app_tick(board_millis());   /* input -> logica -> output, senza attese */
        board_idle();                     /* sleep fino al prossimo tick: niente CPU al 100% */
    }
}

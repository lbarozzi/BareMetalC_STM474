/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... ANCORA DA FARE (passo 16)
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... ANCORA DA FARE (passo 15)
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "blink_app.h"

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> applicazione (che inizializza i suoi driver).
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    blink_app_init();

    while (1) {
        blink_app_step();
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}

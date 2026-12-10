/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 * PASSO 19 -- Bus I2C e ricerca del display: al boot 2 lampi lenti = display
 *   trovato, 10 lampi rapidi = display assente (il firmware funziona lo stesso).
 * PASSO 20 -- Driver SH1106: il display si accende con tutti i pixel bianchi.
 * PASSO 21 -- Framebuffer e font (services/gfx): sul display compare "HELLO".
 * PASSO 22 -- La UI (app/ui.c) mostra stato, periodo e potenziometro.
 * PASSO 23 -- Refresh incrementale (una pagina cambiata per giro) e
 *   ricollegamento automatico del display. Versione finale del laboratorio.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include <stdbool.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "hal_i2c.h"
#include "board.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "sh1106_driver.h"
#include "blink_app.h"
#include "ui.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step23 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

/* PASSO 19: configurazione con campi nominati (guida par. 21.3) */
static const I2cConfig oled_i2c = {
    .bus      = BOARD_OLED_I2C_BUS,
    .speed_hz = BOARD_OLED_I2C_HZ,
};

/* PASSO 19: il display risponde? Bloccante, ma siamo nell'init (watchdog spento) */
static void segnala_display(bool trovato)
{
    uint32_t lampi = trovato ? 2u : 10u;
    uint32_t ms    = trovato ? 300u : 60u;
    for (uint32_t i = 0; i < lampi; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(ms);
        (void)led_set(false);
        hal_timer_delay_ms(ms);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 22/23: la vtable della UI, con il driver vero del display */
static const UiIo ui_io = {
    .write_page = sh1106_write_page,
    .get_ms     = hal_timer_get_ms,
    .reconnect  = sh1106_init,          /* PASSO 23 */
};

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)hal_i2c_init(&oled_i2c);
    bool display_ok = (sh1106_init() == HAL_OK);   /* PASSO 20: probe + sequenza di accensione */
    segnala_display(display_ok);

    (void)blink_app_init(&app_io);
    (void)ui_init(&ui_io, display_ok);       /* PASSO 22 */

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        ui_step();                           /* PASSO 22 */
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}

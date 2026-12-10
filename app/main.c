/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 * PASSO 07 -- Niente piu' variabili globali: valore e ritardo sono locali al loop,
 *   con un tipo che dice quanto sono grandi (uint16_t, uint32_t).
 * PASSO 08 -- Le funzioni HAL restituiscono un esito e hanno timeout.
 *   Se la lettura fallisce il LED lampeggia veloce (segnale di guasto)
 *   invece di bloccarsi per sempre.
 * PASSO 09 -- Loop NON bloccante: ogni attivita' ha il suo periodo, misurato
 *   con il contatore dei millisecondi (puntatore get_ms). Il potenziometro e'
 *   letto ogni 20 ms: girandolo, il lampeggio cambia SUBITO, senza aspettare
 *   la fine di un ritardo di 2 secondi.
 * PASSO 10 -- La formula ha un nome (services/blink_rate.c) e le letture
 *   sono filtrate con una media mobile: il lampeggio non "trema" piu'.
 * PASSO 11 -- Driver con nomi del dominio: led_set(true) invece di
 *   hal_gpio_write(0x0105, HIGH). main non sa piu' su quale pin sia il LED.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdbool.h>
#include <stdint.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "blink_rate.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 02: dove mandiamo l'uscita? Lo decide l'init ---- */
static HalStatus (*set_led)(bool on);    /* PASSO 11: parla di LED, non di pin */

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- PASSO 09: che ore sono (in ms dal boot)? Lo decide l'init ---- */
static uint32_t (*get_ms)(void);

#define RITARDO_GUASTO_MS  50u    /* PASSO 08: lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* PASSO 09: il potenziometro si legge 50 volte al secondo */

int main(void)
{
    /* PASSO 08: gli esiti delle init si possono controllare. Per ora li ignoriamo
       con (void), ma in modo ESPLICITO: chi legge sa che e' una scelta. */
    (void)hal_system_init();                 /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    (void)hal_timer_init();                  /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */
    get_ms   = hal_timer_get_ms;             /* PASSO 09: il loop misura il tempo da qui */

    (void)led_init();                        /* PASSO 11: il driver sa qual e' il pin */
    set_led = led_set;                       /* il loop accendera'/spegnera' da qui */

    (void)pot_init();                        /* se fallisce, le letture restituiranno errore */
    read_analog_value = pot_read_raw;        /* il loop leggera' da qui */

    bool led_acceso = false;                 /* stato del LED: lo ricorda main, non il registro ODR */
    uint32_t ritardo = RITARDO_GUASTO_MS;    /* PASSO 09: vive fuori dal loop, lo aggiorna la lettura */
    AdcFilter filtro;                        /* PASSO 10: stato del filtro, locale a main */
    adc_filter_init(&filtro);
    uint32_t t_lettura = get_ms();           /* istante dell'ultima lettura */
    uint32_t t_led     = get_ms();           /* istante dell'ultimo cambio del LED */

    /* PASSO 09: super-loop NON bloccante (non piu' [NO-09]). A ogni giro si
       controlla se e' "ora" di fare ciascuna attivita'; se non lo e', si passa oltre.
       (now - t0) >= periodo funziona anche quando il contatore a 32 bit
       ricomincia da zero (dopo ~49 giorni): la sottrazione senza segno "si avvolge". */
    while (1) {
        uint32_t now = get_ms();

        /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
        if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
            t_lettura = now;
            uint16_t valore;
            if (read_analog_value(&valore) == HAL_OK) {
                uint16_t media = adc_filter_add(&filtro, valore);   /* PASSO 10: filtro (non piu' [NO-10]) */
                ritardo = blink_period_from_adc(media);             /* PASSO 10: formula con nome (non piu' [NO-02]) */
            } else {
                ritardo = RITARDO_GUASTO_MS;         /* guasto visibile, non un LED fermo */
            }
        }

        /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
        if ((now - t_led) >= ritardo) {
            t_led = now;
            led_acceso = !led_acceso;
            (void)set_led(led_acceso);       /* sotto: BSRR atomico (non piu' [NO-11]) */
        }

        delay_ms(1);                         /* niente da fare: la CPU dorme fino al prossimo tick */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano. (risolto)
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout. (risolto)
 * [NO-09] Super-loop completamente bloccante. (risolto)
 * [NO-10] Una sola lettura ADC, senza filtro. (risolto)
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */

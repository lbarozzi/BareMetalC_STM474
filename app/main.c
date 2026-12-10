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
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static HalStatus (*set_output_pin)(GpioPin pin, GpioState state);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

#define RITARDO_GUASTO_MS  50u    /* PASSO 08: lampeggio veloce = "il sensore non risponde" */

int main(void)
{
    /* PASSO 08: gli esiti delle init si possono controllare. Per ora li ignoriamo
       con (void), ma in modo ESPLICITO: chi legge sa che e' una scelta. */
    (void)hal_system_init();                 /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    (void)hal_timer_init();                  /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    (void)hal_gpio_init_output(PIN_STATUS_LED); /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    (void)hal_adc_init();                    /* se fallisce, le letture restituiranno errore */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        uint16_t valore;
        uint32_t ritardo;
        if (read_analog_value(&valore) == HAL_OK) {  /* PASSO 08: niente piu' attese infinite [NO-08] */
            ritardo = valore / 2u + 150u;            /* 150..2197 ms, formula magica [NO-02]; nessun filtro [NO-10] */
        } else {
            ritardo = RITARDO_GUASTO_MS;             /* guasto visibile, non un LED fermo */
        }

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        (void)set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms(ritardo);                   /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout. (risolto)
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */

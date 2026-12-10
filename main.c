/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- Startup scritto a mano dentro main.c [NO-01] ---- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void Reset_Handler(void);
void Default_Handler(void) { while (1); }   /* ogni fault -> loop muto, nessuna diagnosi [NO-04] */

__attribute__((section(".isr_vector"), used))
const void *vettori[16] = {
    &_estack,
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler,
    SysTick_Handler,                         /* PASSO 03: vettore 15 = interrupt del SysTick */
};

int main(void);

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    main();
    while (1);
}

int main(void)
{
    hal_system_init();                       /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    hal_timer_init();                        /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    hal_gpio_init_output(PIN_STATUS_LED);    /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        valore = read_analog_value();        /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;          /* 150..2197 ms, formula magica [NO-02] */

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms((uint32_t)ritardo);         /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file.
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for.
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */

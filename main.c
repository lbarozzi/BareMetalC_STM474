/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 *   main.c non contiene piu' nessun registro GPIO.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_adc.h"
#include "hal_gpio.h"

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;
int i, j;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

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
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler,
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

/* ---- Delay a ciclo vuoto, "tarato" a occhio [NO-05] ---- */
void aspetta(int ms)
{
    for (i = 0; i < ms; i++)
        for (j = 0; j < 1600; j++)   /* 1600? boh, a 16 MHz con -O0 piu' o meno va [NO-05] */
            __asm__("nop");
}

int main(void)
{
    /* Clock: si resta su HSI16 di default e si spera che vada bene [NO-06] */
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

        aspetta(ritardo);                    /* CPU al 100% per niente [NO-05][NO-09] */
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

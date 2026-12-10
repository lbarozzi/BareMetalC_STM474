/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * Contiene, invariato, il codice che dal passo 01 al passo 11 stava in main.c:
 * i puntatori a funzione impostati nell'init e le due attivita' periodiche.
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"
#include "hal_timer.h"
#include "led_driver.h"
#include "pot_driver.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */

/* ---- Puntatori a funzione: da dove leggo, dove scrivo, che ore sono ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);
static HalStatus (*set_led)(bool on);
static uint32_t  (*get_ms)(void);

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;

void blink_app_init(void)
{
    (void)led_init();
    (void)pot_init();                        /* se fallisce, le letture restituiranno errore */

    read_analog_value = pot_read_raw;
    set_led           = led_set;
    get_ms            = hal_timer_get_ms;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
}

void blink_app_step(void)
{
    uint32_t now = get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (read_analog_value(&valore) == HAL_OK) {
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
    if ((now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)set_led(led_acceso);
    }
}

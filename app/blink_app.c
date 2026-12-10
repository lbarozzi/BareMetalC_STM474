/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: i tre puntatori separati diventano un unico puntatore a BlinkAppIo.
 *   Nessun #include di driver o HAL (tranne hal_common.h per HalStatus).
 * PASSO 15: con l'opzione CMake LAB_PROVA_BLOCCO=ON, girando il potenziometro
 *   a fondo corsa il programma si blocca apposta (per vedere il watchdog).
 * PASSO 16: con LAB_PROVA_FAULT=ON, a fondo corsa si divide per zero (fault).
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */

/* ---- PASSO 13: un solo puntatore alla "tabella" delle funzioni ---- */
static const BlinkAppIo *io;

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = io->get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (io->read_pot(&valore) == HAL_OK) {
#ifdef LAB_PROVA_BLOCCO
            if (valore > 4000u) {
                for (;;) {
                }                            /* blocco provocato: solo il watchdog ci tira fuori */
            }
#endif
#ifdef LAB_PROVA_FAULT
            if (valore > 4000u) {
                volatile uint32_t zero = 0u;     /* volatile: il compilatore non puo' "vedere" lo zero */
                ritardo = 1000u / zero;          /* UsageFault -> fault handler -> reset */
            }
#endif
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
    if ((now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}

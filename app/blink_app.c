/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: le funzioni del mondo esterno arrivano dalla vtable BlinkAppIo.
 * PASSO 15/16: opzioni LAB_PROVA_BLOCCO / LAB_PROVA_FAULT (potenziometro a fondo corsa).
 * PASSO 17: pulsante con debounce.
 * PASSO 18: i booleani diventano una macchina a stati switch/case (guida par. 25).
 *   Il ciclo e' diviso in tre fasi (guida par. 27.2):
 *     1. ingressi  -> producono EVENTI
 *     2. logica    -> la macchina a stati decide lo STATO
 *     3. uscite    -> dipendono solo dallo stato
 * PASSO 22: funzioni di lettura (getter) per la UI.
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"
#include "debounce.h"

#define RITARDO_GUASTO_MS   50u   /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS  20u   /* il potenziometro si legge 50 volte al secondo */
#define PERIODO_PULSANTE_MS 10u   /* il pulsante si campiona ogni 10 ms... */
#define CAMPIONI_STABILI     3u   /* ...e deve restare uguale per 3 campioni = 30 ms */

/* Eventi: cosa e' successo (guida par. 23.2) */
typedef enum {
    EVT_NONE = 0,
    EVT_BUTTON,        /* pulsante premuto (gia' filtrato) */
    EVT_SENSOR_OK,     /* lettura del potenziometro riuscita */
    EVT_SENSOR_FAIL,   /* lettura fallita */
} AppEvent;

static const BlinkAppIo *io;

static AppState  state;
static bool      sensore_ok;             /* esito dell'ultima lettura: serve alla guard condition */
static bool      led_acceso;
static uint32_t  ritardo;
static uint16_t  valore_filtrato;        /* PASSO 22: per la UI */
static uint32_t  t_lettura;
static uint32_t  t_pulsante;
static uint32_t  t_led;
static AdcFilter filtro;
static Debounce  pulsante;

/* ---- 1. Ingressi: producono eventi ------------------------------------ */

static AppEvent poll_button(void)
{
    bool premuto;
    if (io->read_button(&premuto) != HAL_OK) {
        return EVT_NONE;
    }
    return debounce_update(&pulsante, premuto) ? EVT_BUTTON : EVT_NONE;
}

static AppEvent poll_sensor(void)
{
    uint16_t valore;
    if (io->read_pot(&valore) != HAL_OK) {
        sensore_ok = false;
        return EVT_SENSOR_FAIL;
    }
#ifdef LAB_PROVA_BLOCCO
    if (valore > 4000u) {
        for (;;) {
        }                                /* blocco provocato: solo il watchdog ci tira fuori */
    }
#endif
#ifdef LAB_PROVA_FAULT
    if (valore > 4000u) {
        volatile uint32_t zero = 0u;     /* volatile: il compilatore non puo' "vedere" lo zero */
        valore = (uint16_t)(1000u / zero);   /* UsageFault -> fault handler -> reset */
    }
#endif
    sensore_ok = true;
    valore_filtrato = adc_filter_add(&filtro, valore);
    ritardo = blink_period_from_adc(valore_filtrato);
    return EVT_SENSOR_OK;
}

/* ---- 2. Logica: la macchina a stati (guida par. 25.1) ----------------- */

static void enter_state(AppState next, uint32_t now)
{
    state = next;
    t_led = now;
    led_acceso = false;                  /* azione d'ingresso comune: si parte da LED spento */
    (void)io->set_led(false);
}

static void handle_event(AppEvent evt, uint32_t now)
{
    if (evt == EVT_NONE) {
        return;
    }
    switch (state) {
    case APP_STATE_RUNNING:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_PAUSED, now); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now); }
        break;

    case APP_STATE_PAUSED:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_RUNNING, now); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now); }   /* il guasto si vede anche in pausa */
        break;

    case APP_STATE_FAULT:
        /* Il guasto resta finche' l'operatore non lo riconosce con il pulsante,
           e solo se il sensore e' tornato a funzionare (guard condition, guida par. 24.3) */
        if (evt == EVT_BUTTON && sensore_ok) { enter_state(APP_STATE_RUNNING, now); }
        break;

    default:
        enter_state(APP_STATE_FAULT, now);   /* stato impossibile: si va nel sicuro */
        break;
    }
}

/* ---- 3. Uscite: dipendono SOLO dallo stato ----------------------------- */

static void update_outputs(uint32_t now)
{
    uint32_t periodo;
    switch (state) {
    case APP_STATE_RUNNING: periodo = ritardo;            break;
    case APP_STATE_FAULT:   periodo = RITARDO_GUASTO_MS;  break;
    default:                return;      /* PAUSED: LED spento e fermo */
    }
    if ((now - t_led) >= periodo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}

/* ---- API pubblica ------------------------------------------------------ */

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0
        || app_io->read_button == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    uint32_t now = io->get_ms();
    ritardo    = RITARDO_GUASTO_MS;
    valore_filtrato = 0u;
    sensore_ok = false;
    t_lettura  = now;
    t_pulsante = now;
    adc_filter_init(&filtro);
    debounce_init(&pulsante, CAMPIONI_STABILI, false);
    enter_state(APP_STATE_RUNNING, now);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    if ((now - t_pulsante) >= PERIODO_PULSANTE_MS) {
        t_pulsante = now;
        handle_event(poll_button(), now);
    }
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        handle_event(poll_sensor(), now);
    }
    update_outputs(now);
}

AppState blink_app_get_state(void)
{
    return state;
}

const char *blink_app_state_name(AppState s)
{
    switch (s) {
    case APP_STATE_RUNNING: return "RUN";
    case APP_STATE_PAUSED:  return "PAUSA";
    case APP_STATE_FAULT:   return "GUASTO";
    default:                return "?";
    }
}

uint16_t blink_app_get_pot_value(void)
{
    return valore_filtrato;
}

uint32_t blink_app_get_period_ms(void)
{
    return (state == APP_STATE_FAULT) ? RITARDO_GUASTO_MS : ritardo;
}

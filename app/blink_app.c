/*
 * blink_app.c -- vedi blink_app.h.
 * Livello: Application. Include solo Services e Drivers, MAI la HAL.
 */
#include "blink_app.h"
#include "blink_rate.h"      /* Services */
#include "debounce.h"        /* Services */
#include "led_driver.h"      /* Drivers */
#include "pot_driver.h"      /* Drivers */
#include "button_driver.h"   /* Drivers */

typedef enum {
    EVT_NONE = 0,
    EVT_BUTTON,        /* pulsante premuto (gia' filtrato) */
    EVT_SENSOR_OK,     /* lettura del potenziometro riuscita */
    EVT_SENSOR_FAIL,   /* APP_SENSOR_FAIL_THRESHOLD errori di fila */
} AppEvent;

static const BlinkRateConfig k_rate_cfg = {
    .raw_max         = POT_RAW_MAX,
    .min_interval_ms = 50u,
    .max_interval_ms = 1000u,
    .deadband_ms     = 5u,
};

static AppState  s_state;
static Debounce  s_button;
static uint8_t   s_fail_count;
static uint32_t  s_last_sample_ms;
static uint32_t  s_last_toggle_ms;

/* ── Ingressi: producono eventi ─────────────────────────────────────── */

static AppEvent poll_button(void)
{
    return debounce_update(&s_button, button_driver_is_pressed(BUTTON_USER)) ? EVT_BUTTON : EVT_NONE;
}

static AppEvent poll_sensor(void)
{
    uint16_t raw;
    if (pot_driver_read_raw(&raw) == POT_OK) {
        s_fail_count = 0u;
        (void)blink_rate_update(raw);
        return EVT_SENSOR_OK;
    }
    if (s_fail_count < APP_SENSOR_FAIL_THRESHOLD) {
        s_fail_count++;
    }
    return (s_fail_count >= APP_SENSOR_FAIL_THRESHOLD) ? EVT_SENSOR_FAIL : EVT_NONE;
}

/* ── Logica: la macchina a stati (switch/case, guida par. 25) ─────────── */

static void enter_state(AppState next, uint32_t now_ms)
{
    s_state = next;
    s_last_toggle_ms = now_ms;
    /* Azione d'ingresso comune: si parte sempre da LED spento */
    (void)led_driver_set(LED_STATUS, false);
}

static void handle_event(AppEvent evt, uint32_t now_ms)
{
    switch (s_state) {
    case APP_STATE_RUNNING:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_PAUSED, now_ms); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now_ms); }
        break;
    case APP_STATE_PAUSED:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_RUNNING, now_ms); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now_ms); }
        break;
    case APP_STATE_FAULT:
        if (evt == EVT_SENSOR_OK)        { enter_state(APP_STATE_RUNNING, now_ms); }
        break;
    default:
        enter_state(APP_STATE_FAULT, now_ms);   /* stato impossibile: si va nel sicuro */
        break;
    }
}

/* ── Uscite: dipendono SOLO dallo stato (guida par. 27.2) ─────────────── */

static void update_outputs(uint32_t now_ms)
{
    uint32_t interval;
    switch (s_state) {
    case APP_STATE_RUNNING: interval = blink_rate_get_interval_ms(); break;
    case APP_STATE_FAULT:   interval = APP_FAULT_BLINK_MS;          break;
    default:                return;                                  /* PAUSED: LED fermo */
    }
    if ((now_ms - s_last_toggle_ms) >= interval) {
        s_last_toggle_ms = now_ms;
        (void)led_driver_toggle(LED_STATUS);
    }
}

/* ── API pubblica ─────────────────────────────────────────────────────── */

void blink_app_init(uint32_t now_ms, bool hardware_ok)
{
    blink_rate_init(&k_rate_cfg);
    debounce_init(&s_button, APP_BUTTON_STABLE_SAMPLES, false);
    s_fail_count = 0u;
    s_last_sample_ms = now_ms - APP_SAMPLE_PERIOD_MS;    /* prima lettura subito */
    enter_state(hardware_ok ? APP_STATE_RUNNING : APP_STATE_FAULT, now_ms);
}

void blink_app_tick(uint32_t now_ms)
{
    uint32_t sample_period = (s_state == APP_STATE_FAULT) ? APP_FAULT_RETRY_MS : APP_SAMPLE_PERIOD_MS;

    if ((now_ms - s_last_sample_ms) >= sample_period) {
        s_last_sample_ms = now_ms;
        handle_event(poll_button(), now_ms);   /* 1. input  2. logica */
        handle_event(poll_sensor(), now_ms);
    }
    update_outputs(now_ms);                    /* 3. output */
}

AppState blink_app_get_state(void)
{
    return s_state;
}

const char *blink_app_state_str(AppState state)
{
    static const char *const names[APP_STATE_COUNT] = {
        [APP_STATE_RUNNING] = "RUN",
        [APP_STATE_PAUSED]  = "PAUSA",
        [APP_STATE_FAULT]   = "GUASTO",
    };
    return ((unsigned)state < (unsigned)APP_STATE_COUNT) ? names[state] : "?";
}

uint32_t blink_app_get_interval_ms(void)
{
    return blink_rate_get_interval_ms();
}

uint16_t blink_app_get_pot_raw(void)
{
    return blink_rate_get_filtered_raw();
}

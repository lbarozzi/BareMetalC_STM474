/*
 * blink_app.c -- vedi blink_app.h.
 * Livello: Application. Include solo Services e Drivers, MAI la HAL.
 */
#include "blink_app.h"
#include "blink_rate.h"     /* Services */
#include "led_driver.h"     /* Drivers */
#include "pot_driver.h"     /* Drivers */

#define SAMPLE_PERIOD_MS   10u     /* lettura del potenziometro ogni 10 ms (guida par. 27.3) */

static const BlinkRateConfig k_rate_cfg = {
    .raw_max         = POT_RAW_MAX,
    .min_interval_ms = 50u,
    .max_interval_ms = 1000u,
    .deadband_ms     = 5u,
};

static uint32_t s_last_sample_ms;
static uint32_t s_last_toggle_ms;

void blink_app_init(uint32_t now_ms)
{
    blink_rate_init(&k_rate_cfg);
    s_last_sample_ms = now_ms - SAMPLE_PERIOD_MS;   /* prima lettura subito */
    s_last_toggle_ms = now_ms;
}

void blink_app_tick(uint32_t now_ms)
{
    /* 1. Input: un campione ogni SAMPLE_PERIOD_MS */
    if ((now_ms - s_last_sample_ms) >= SAMPLE_PERIOD_MS) {
        s_last_sample_ms = now_ms;
        uint16_t raw;
        if (pot_driver_read_raw(&raw) == POT_OK) {
            (void)blink_rate_update(raw);
        }
        /* errore di lettura: per ora si tiene l'ultimo valore (passo 4: stato FAULT) */
    }

    /* 2+3. Logica e output: e' ora di commutare il LED? */
    if ((now_ms - s_last_toggle_ms) >= blink_rate_get_interval_ms()) {
        s_last_toggle_ms = now_ms;
        (void)led_driver_toggle(LED_STATUS);
    }
}

uint32_t blink_app_get_interval_ms(void)
{
    return blink_rate_get_interval_ms();
}

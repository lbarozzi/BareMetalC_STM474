/*
 * blink_rate.c -- vedi blink_rate.h.
 * Livello: Services. Nessun #include di HAL o driver: e' logica pura.
 */
#include "blink_rate.h"
#include <stdbool.h>

/* Stato privato del modulo (static: invisibile da fuori, guida par. 11.2) */
static BlinkRateConfig s_cfg;
static uint16_t s_samples[BLINK_RATE_FILTER_LEN];
static uint32_t s_sum;
static uint8_t  s_next;
static bool     s_primed;
static uint16_t s_filtered;
static uint32_t s_interval_ms;

static uint16_t clamp_raw(uint16_t raw)
{
    return (raw > s_cfg.raw_max) ? s_cfg.raw_max : raw;
}

/* Mappatura lineare raw -> [min, max] con arrotondamento */
static uint32_t map_to_interval(uint16_t raw)
{
    uint32_t span = s_cfg.max_interval_ms - s_cfg.min_interval_ms;
    return s_cfg.min_interval_ms
         + ((uint32_t)raw * span + s_cfg.raw_max / 2u) / s_cfg.raw_max;
}

static uint32_t abs_diff(uint32_t a, uint32_t b)
{
    return (a > b) ? (a - b) : (b - a);
}

void blink_rate_init(const BlinkRateConfig *cfg)
{
    s_cfg = *cfg;
    if (s_cfg.raw_max == 0u) {
        s_cfg.raw_max = 1u;                         /* evita la divisione per zero */
    }
    if (s_cfg.max_interval_ms < s_cfg.min_interval_ms) {
        s_cfg.max_interval_ms = s_cfg.min_interval_ms;
    }
    s_sum = 0u;
    s_next = 0u;
    s_primed = false;
    s_filtered = 0u;
    s_interval_ms = s_cfg.max_interval_ms;          /* prima della prima lettura: lento */
}

uint32_t blink_rate_update(uint16_t raw)
{
    raw = clamp_raw(raw);

    if (!s_primed) {
        /* Primo campione: riempie il filtro, cosi' non parte da zero */
        for (uint8_t i = 0; i < BLINK_RATE_FILTER_LEN; i++) {
            s_samples[i] = raw;
        }
        s_sum = (uint32_t)raw * BLINK_RATE_FILTER_LEN;
        s_primed = true;
        s_filtered = raw;
        s_interval_ms = map_to_interval(raw);
        return s_interval_ms;
    }

    /* Media mobile: tolgo il campione piu' vecchio, aggiungo il nuovo */
    s_sum -= s_samples[s_next];
    s_samples[s_next] = raw;
    s_sum += raw;
    s_next = (uint8_t)((s_next + 1u) % BLINK_RATE_FILTER_LEN);
    s_filtered = (uint16_t)(s_sum / BLINK_RATE_FILTER_LEN);

    uint32_t candidate = map_to_interval(s_filtered);
    bool at_limit = (candidate == s_cfg.min_interval_ms) || (candidate == s_cfg.max_interval_ms);
    if (at_limit || abs_diff(candidate, s_interval_ms) >= s_cfg.deadband_ms) {
        s_interval_ms = candidate;
    }
    return s_interval_ms;
}

uint32_t blink_rate_get_interval_ms(void)
{
    return s_interval_ms;
}

uint16_t blink_rate_get_filtered_raw(void)
{
    return s_filtered;
}

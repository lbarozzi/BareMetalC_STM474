/*
 * test_blink_rate.c -- test del servizio blink_rate (logica pura: nessun mock).
 */
#include "blink_rate.h"
#include "unit_test.h"

static const BlinkRateConfig k_cfg = {
    .raw_max = 4095u, .min_interval_ms = 50u, .max_interval_ms = 1000u, .deadband_ms = 5u,
};

static void test_extremes_map_to_min_and_max(void)
{
    blink_rate_init(&k_cfg);
    CHECK_EQ(50u, blink_rate_update(0u));

    blink_rate_init(&k_cfg);
    CHECK_EQ(1000u, blink_rate_update(4095u));
}

static void test_midpoint_is_linear(void)
{
    blink_rate_init(&k_cfg);
    CHECK_EQ(525u, blink_rate_update(2048u));   /* 50 + 2048*950/4095 = 525.1 */
}

static void test_out_of_range_is_clamped(void)
{
    blink_rate_init(&k_cfg);
    CHECK_EQ(1000u, blink_rate_update(60000u));
}

static void test_single_spike_is_filtered(void)
{
    blink_rate_init(&k_cfg);
    (void)blink_rate_update(2048u);                 /* filtro "pieno" a 2048 */
    uint32_t after_spike = blink_rate_update(4095u);/* un solo campione anomalo */
    /* media = (7*2048 + 4095)/8 = 2303 -> 584 ms, molto lontano dai 1000 del picco */
    CHECK(after_spike < 600u);
    CHECK(after_spike > 525u);
}

static void test_small_noise_is_ignored_by_deadband(void)
{
    blink_rate_init(&k_cfg);
    uint32_t start = blink_rate_update(2048u);
    for (int i = 0; i < 20; i++) {
        /* rumore di +-8 conteggi = +-2 ms: sotto la deadband di 5 ms */
        CHECK_EQ(start, blink_rate_update((i % 2) ? 2056u : 2040u));
    }
}

static void test_filter_converges_to_new_value(void)
{
    blink_rate_init(&k_cfg);
    (void)blink_rate_update(0u);
    for (unsigned i = 0; i < BLINK_RATE_FILTER_LEN; i++) {
        (void)blink_rate_update(4095u);
    }
    CHECK_EQ(1000u, blink_rate_get_interval_ms());
    CHECK_EQ(4095u, blink_rate_get_filtered_raw());
}

int main(void)
{
    RUN_TEST(test_extremes_map_to_min_and_max);
    RUN_TEST(test_midpoint_is_linear);
    RUN_TEST(test_out_of_range_is_clamped);
    RUN_TEST(test_single_spike_is_filtered);
    RUN_TEST(test_small_noise_is_ignored_by_deadband);
    RUN_TEST(test_filter_converges_to_new_value);
    return TEST_SUMMARY();
}

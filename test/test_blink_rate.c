/*
 * test_blink_rate.c -- test su PC del servizio blink_rate (logica pura).
 * Guida par. 32.3: i Services si testano direttamente, senza mock.
 */
#include "unit_test.h"
#include "blink_rate.h"

static void test_period_at_the_ends(void)
{
    CHECK_EQ(BLINK_PERIOD_MIN_MS, blink_period_from_adc(0));
    CHECK_EQ(BLINK_PERIOD_MAX_MS, blink_period_from_adc(ADC_FULL_SCALE));
}

static void test_period_is_clamped_above_full_scale(void)
{
    CHECK_EQ(BLINK_PERIOD_MAX_MS, blink_period_from_adc(60000));
}

static void test_period_grows_with_adc(void)
{
    uint32_t prev = blink_period_from_adc(0);
    for (uint16_t v = 1; v <= ADC_FULL_SCALE; v++) {
        uint32_t p = blink_period_from_adc(v);
        CHECK(p >= prev);
        prev = p;
    }
}

static void test_filter_first_sample_passes_through(void)
{
    AdcFilter f;
    adc_filter_init(&f);
    CHECK_EQ(1000, adc_filter_add(&f, 1000));
}

static void test_filter_removes_a_single_spike(void)
{
    AdcFilter f;
    adc_filter_init(&f);
    for (unsigned i = 0; i < ADC_FILTER_LEN; i++) {
        adc_filter_add(&f, 2000);
    }
    /* un picco isolato a 4095 sposta la media di (4095-2000)/8 = 261 */
    CHECK_EQ(2000 + (4095 - 2000) / ADC_FILTER_LEN, adc_filter_add(&f, 4095));
}

static void test_filter_settles_on_new_value(void)
{
    AdcFilter f;
    adc_filter_init(&f);
    adc_filter_add(&f, 0);
    uint16_t out = 0;
    for (unsigned i = 0; i < ADC_FILTER_LEN; i++) {
        out = adc_filter_add(&f, 3000);
    }
    CHECK_EQ(3000, out);   /* dopo LEN campioni il vecchio valore e' sparito */
}

int main(void)
{
    RUN_TEST(test_period_at_the_ends);
    RUN_TEST(test_period_is_clamped_above_full_scale);
    RUN_TEST(test_period_grows_with_adc);
    RUN_TEST(test_filter_first_sample_passes_through);
    RUN_TEST(test_filter_removes_a_single_spike);
    RUN_TEST(test_filter_settles_on_new_value);
    return TEST_SUMMARY();
}

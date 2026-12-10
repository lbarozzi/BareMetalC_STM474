/*
 * test_debounce.c -- test su PC del servizio debounce (logica pura, guida par. 32.3).
 */
#include "debounce.h"
#include "unit_test.h"

static void test_press_needs_stable_samples(void)
{
    Debounce d;
    debounce_init(&d, 3u, false);
    CHECK(!debounce_update(&d, true));
    CHECK(!debounce_update(&d, true));
    CHECK(debounce_update(&d, true));      /* terzo campione uguale: pressione accettata */
    CHECK(debounce_is_pressed(&d));
}

static void test_bounce_is_rejected(void)
{
    Debounce d;
    debounce_init(&d, 3u, false);
    bool raw[] = { true, false, true, false, true, true, false };
    for (unsigned i = 0; i < sizeof raw / sizeof raw[0]; i++) {
        CHECK(!debounce_update(&d, raw[i]));
    }
    CHECK(!debounce_is_pressed(&d));
}

static void test_edge_is_reported_once(void)
{
    Debounce d;
    debounce_init(&d, 2u, false);
    int edges = 0;
    for (int i = 0; i < 10; i++) {
        edges += debounce_update(&d, true) ? 1 : 0;   /* pulsante tenuto premuto */
    }
    CHECK_EQ(1, edges);
}

static void test_release_does_not_report_edge(void)
{
    Debounce d;
    debounce_init(&d, 2u, true);           /* parte premuto */
    CHECK(!debounce_update(&d, false));
    CHECK(!debounce_update(&d, false));    /* rilascio accettato, ma non e' un "press" */
    CHECK(!debounce_is_pressed(&d));
}

int main(void)
{
    RUN_TEST(test_press_needs_stable_samples);
    RUN_TEST(test_bounce_is_rejected);
    RUN_TEST(test_edge_is_reported_once);
    RUN_TEST(test_release_does_not_report_edge);
    return TEST_SUMMARY();
}

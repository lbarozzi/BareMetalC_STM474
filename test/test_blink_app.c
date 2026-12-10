/*
 * test_blink_app.c -- test su PC dell'applicazione con una BlinkAppIo FINTA.
 * Guida par. 13.4 e 33: il mock si inietta attraverso la vtable.
 *
 * Il tempo e' finto anche lui: fake_now avanza solo quando lo decide il test,
 * quindi 10 secondi di funzionamento si simulano in pochi microsecondi.
 */
#include "unit_test.h"
#include "blink_app.h"
#include "blink_rate.h"

/* ---- Il mondo finto ---- */
static uint32_t  fake_now;
static uint16_t  fake_pot_value;
static HalStatus fake_pot_status;
static bool      fake_led_on;
static int       fake_led_toggles;
static bool      fake_button;

static HalStatus fake_read_pot(uint16_t *out_value)
{
    *out_value = fake_pot_value;
    return fake_pot_status;
}

static HalStatus fake_set_led(bool on)
{
    if (on != fake_led_on) {
        fake_led_toggles++;
    }
    fake_led_on = on;
    return HAL_OK;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static HalStatus fake_read_button(bool *out_pressed)
{
    *out_pressed = fake_button;
    return HAL_OK;
}

static const BlinkAppIo fake_io = {
    .read_pot = fake_read_pot,
    .set_led  = fake_set_led,
    .get_ms      = fake_get_ms,
    .read_button = fake_read_button,
};

static void setup(uint32_t start_ms, uint16_t pot, HalStatus pot_status)
{
    fake_now         = start_ms;
    fake_pot_value   = pot;
    fake_pot_status  = pot_status;
    fake_led_on      = false;
    fake_led_toggles = 0;
    fake_button      = false;
    CHECK_EQ(HAL_OK, blink_app_init(&fake_io));
}

/* Fa girare il super-loop per `ms` millisecondi simulati, un giro per ms */
static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        blink_app_step();
    }
}

/* Conta i cambi di stato del LED in una finestra di `ms`, dopo un assestamento di 1 s */
static int toggles_in(uint32_t ms)
{
    run_for(1000);
    fake_led_toggles = 0;
    run_for(ms);
    return fake_led_toggles;
}

/* ---- I test ---- */

static void test_init_rejects_missing_functions(void)
{
    BlinkAppIo incomplete = fake_io;
    incomplete.set_led = 0;
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(&incomplete));
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(0));
}

static void test_pot_at_minimum_blinks_fast(void)
{
    setup(0, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* 150 ms -> 20 cambi in 3 s */
}

static void test_pot_at_maximum_blinks_slow(void)
{
    setup(0, ADC_FULL_SCALE, HAL_OK);
    CHECK_EQ(11000 / BLINK_PERIOD_MAX_MS, toggles_in(11000)); /* 2200 ms -> 5 cambi in 11 s */
}

static void test_read_error_gives_fault_blink(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    CHECK_EQ(1000 / 50, toggles_in(1000));                    /* 50 ms -> 20 cambi in 1 s */
}

static void test_works_across_counter_wraparound(void)
{
    /* Il contatore a 32 bit ricomincia da zero dopo ~49,7 giorni. Si parte 1234 ms
       prima: dopo il secondo di assestamento la finestra di 3 s contiene lo zero.
       (1234 e non 1500: con un multiplo di 150 un cambio cadrebbe proprio su
       0xFFFFFFFF e anche il codice sbagliato "now >= t + periodo" passerebbe.) */
    setup(0xFFFFFFFFu - 1234u, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));
}

/* Simula una pressione "pulita" di 100 ms */
static void press_button(void)
{
    fake_button = true;
    run_for(100);
    fake_button = false;
    run_for(100);
}

static void test_button_pauses_and_resumes(void)
{
    setup(0, 0, HAL_OK);
    run_for(1000);
    press_button();
    CHECK(!fake_led_on);                                      /* in pausa: LED spento... */
    CHECK_EQ(0, toggles_in(3000));                            /* ...e fermo */
    press_button();
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* riparte */
}

static void test_bouncing_press_counts_once(void)
{
    setup(0, 0, HAL_OK);
    run_for(1000);
    /* rimbalzi: 4 ms premuto / 4 ms rilasciato per 40 ms, poi premuto stabile */
    for (int i = 0; i < 5; i++) {
        fake_button = true;  run_for(4);
        fake_button = false; run_for(4);
    }
    fake_button = true;  run_for(100);
    fake_button = false; run_for(100);
    CHECK_EQ(0, toggles_in(3000));                            /* UNA pausa, non pausa+ripresa+... */
}

/* ---- PASSO 18: macchina a stati ---- */

static void test_starts_running(void)
{
    setup(0, 2000, HAL_OK);
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_button_toggles_running_and_paused(void)
{
    setup(0, 2000, HAL_OK);
    run_for(100);
    press_button();
    CHECK_EQ(APP_STATE_PAUSED, blink_app_get_state());
    press_button();
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_sensor_failure_goes_to_fault_even_when_paused(void)
{
    setup(0, 2000, HAL_OK);
    run_for(100);
    press_button();
    fake_pot_status = HAL_ERR_TIMEOUT;
    run_for(100);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());
}

static void test_fault_is_latched_until_button(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    run_for(100);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());
    fake_pot_status = HAL_OK;                 /* il sensore torna a funzionare... */
    run_for(1000);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());   /* ...ma il guasto resta segnalato */
    press_button();
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_button_ignored_while_sensor_still_failing(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    run_for(100);
    /* Si controlla a OGNI millisecondo: un'uscita sbagliata verso RUNNING durerebbe
       meno di 20 ms (la lettura successiva riporterebbe in FAULT) e sfuggirebbe
       a un solo controllo finale. */
    bool sempre_fault = true;
    fake_button = true;                       /* guard condition falsa */
    for (int i = 0; i < 200; i++) {
        run_for(1);
        sempre_fault = sempre_fault && (blink_app_get_state() == APP_STATE_FAULT);
    }
    fake_button = false;
    CHECK(sempre_fault);
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_pot_at_minimum_blinks_fast);
    RUN_TEST(test_pot_at_maximum_blinks_slow);
    RUN_TEST(test_read_error_gives_fault_blink);
    RUN_TEST(test_works_across_counter_wraparound);
    RUN_TEST(test_button_pauses_and_resumes);
    RUN_TEST(test_bouncing_press_counts_once);
    RUN_TEST(test_starts_running);
    RUN_TEST(test_button_toggles_running_and_paused);
    RUN_TEST(test_sensor_failure_goes_to_fault_even_when_paused);
    RUN_TEST(test_fault_is_latched_until_button);
    RUN_TEST(test_button_ignored_while_sensor_still_failing);
    return TEST_SUMMARY();
}

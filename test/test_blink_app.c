/*
 * test_blink_app.c -- test dell'applicazione e della sua macchina a stati
 * con la HAL mock: tutto il firmware sopra la HAL gira su PC (guida par. 32.2, 33.3).
 *
 * Il tempo e' simulato: run_for() chiama blink_app_tick() come farebbe il
 * super-loop, un millisecondo alla volta.
 */
#include "blink_app.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "hal_gpio_mock.h"
#include "hal_adc_mock.h"
#include "unit_test.h"

#define PIN_LD2   GPIO_PIN(GPIO_PORT_A, 5)
#define PIN_B1    GPIO_PIN(GPIO_PORT_C, 13)
#define ADC_POT   1u

static uint32_t s_now;

static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        s_now++;
        blink_app_tick(s_now);
    }
}

static void setup(uint16_t pot_raw)
{
    hal_gpio_mock_reset();
    hal_adc_mock_reset();
    hal_adc_mock_set_value(ADC_POT, pot_raw);
    led_driver_init();
    button_driver_init();
    pot_driver_init();
    s_now = 1000u;
    blink_app_init(s_now, true);
}

static void press_button(void)
{
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_HIGH);
    run_for(APP_SAMPLE_PERIOD_MS * (APP_BUTTON_STABLE_SAMPLES + 1u));
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_LOW);
    run_for(APP_SAMPLE_PERIOD_MS * (APP_BUTTON_STABLE_SAMPLES + 1u));
}

static void test_starts_running(void)
{
    setup(0u);
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_pot_at_zero_blinks_every_50ms(void)
{
    setup(0u);
    run_for(1000u);
    /* 1000 ms / 50 ms = 20 commutazioni (+-1 per l'allineamento della prima) */
    unsigned edges = hal_gpio_mock_edge_count(PIN_LD2);
    CHECK(edges >= 19u && edges <= 21u);
    CHECK_EQ(50u, blink_app_get_interval_ms());
}

static void test_pot_at_max_blinks_every_second(void)
{
    setup(POT_RAW_MAX);
    run_for(3000u);
    unsigned edges = hal_gpio_mock_edge_count(PIN_LD2);
    CHECK(edges >= 2u && edges <= 3u);
}

static void test_pot_is_sampled_every_10ms(void)
{
    setup(2000u);
    unsigned before = hal_adc_mock_read_count();
    run_for(100u);
    CHECK_EQ(10u, hal_adc_mock_read_count() - before);
}

static void test_button_pauses_and_resumes(void)
{
    setup(0u);
    press_button();
    CHECK_EQ(APP_STATE_PAUSED, blink_app_get_state());
    CHECK_EQ(GPIO_PIN_LOW, hal_gpio_mock_read_output(PIN_LD2));

    unsigned edges = hal_gpio_mock_edge_count(PIN_LD2);
    run_for(500u);
    CHECK_EQ(edges, hal_gpio_mock_edge_count(PIN_LD2));   /* in pausa il LED e' fermo */

    press_button();
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_short_glitch_on_button_is_ignored(void)
{
    setup(0u);
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_HIGH);
    run_for(APP_SAMPLE_PERIOD_MS);                      /* un solo campione alto */
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_LOW);
    run_for(100u);
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_sensor_failure_goes_to_fault_then_recovers(void)
{
    setup(0u);
    hal_adc_mock_set_fail(true);
    run_for(APP_SAMPLE_PERIOD_MS * APP_SENSOR_FAIL_THRESHOLD);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());

    unsigned edges = hal_gpio_mock_edge_count(PIN_LD2);
    run_for(1000u);
    unsigned fault_edges = hal_gpio_mock_edge_count(PIN_LD2) - edges;
    CHECK(fault_edges >= 9u && fault_edges <= 11u);      /* lampeggio a 100 ms */

    hal_adc_mock_set_fail(false);
    run_for(APP_FAULT_RETRY_MS);
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_single_sensor_error_is_tolerated(void)
{
    setup(0u);
    hal_adc_mock_set_fail(true);
    run_for(APP_SAMPLE_PERIOD_MS);                      /* un errore isolato */
    hal_adc_mock_set_fail(false);
    run_for(100u);
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_init_with_broken_hardware_starts_in_fault(void)
{
    setup(0u);
    blink_app_init(s_now, false);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());
}

static void test_button_is_ignored_in_fault(void)
{
    setup(0u);
    blink_app_init(s_now, false);
    hal_adc_mock_set_fail(true);
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_HIGH);
    /* Controllo a OGNI millisecondo: anche un'uscita da FAULT di 1 ms e' un errore */
    bool always_fault = true;
    for (int i = 0; i < 2000; i++) {
        run_for(1u);
        always_fault = always_fault && (blink_app_get_state() == APP_STATE_FAULT);
    }
    CHECK(always_fault);
}

static void test_millis_overflow_does_not_stop_blinking(void)
{
    setup(0u);
    s_now = 0xFFFFFF00u;                                 /* ~49 giorni dopo il boot */
    blink_app_init(s_now, true);
    run_for(1000u);                                      /* attraversa lo 0 */
    unsigned edges = hal_gpio_mock_edge_count(PIN_LD2);
    CHECK(edges >= 19u);
}

int main(void)
{
    RUN_TEST(test_starts_running);
    RUN_TEST(test_pot_at_zero_blinks_every_50ms);
    RUN_TEST(test_pot_at_max_blinks_every_second);
    RUN_TEST(test_pot_is_sampled_every_10ms);
    RUN_TEST(test_button_pauses_and_resumes);
    RUN_TEST(test_short_glitch_on_button_is_ignored);
    RUN_TEST(test_sensor_failure_goes_to_fault_then_recovers);
    RUN_TEST(test_single_sensor_error_is_tolerated);
    RUN_TEST(test_init_with_broken_hardware_starts_in_fault);
    RUN_TEST(test_button_is_ignored_in_fault);
    RUN_TEST(test_millis_overflow_does_not_stop_blinking);
    return TEST_SUMMARY();
}

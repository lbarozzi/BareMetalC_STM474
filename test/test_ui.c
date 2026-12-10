/*
 * test_ui.c -- test dell'interfaccia sul display: invio incrementale delle
 * pagine e robustezza (display assente o staccato non ferma il LED).
 */
#include "ui.h"
#include "blink_app.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "ssd1306_driver.h"
#include "gfx.h"
#include "hal_gpio_mock.h"
#include "hal_adc_mock.h"
#include "hal_i2c_mock.h"
#include "unit_test.h"

#define PIN_LD2  GPIO_PIN(GPIO_PORT_A, 5)

static uint32_t s_now;

static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        s_now++;
        blink_app_tick(s_now);
        ui_tick(s_now);
    }
}

static void setup(bool display_present)
{
    hal_gpio_mock_reset();
    hal_adc_mock_reset();
    hal_i2c_mock_reset();
    if (display_present) hal_i2c_mock_add_device(0x3C);
    hal_adc_mock_set_value(1u, 0u);
    led_driver_init();
    button_driver_init();
    pot_driver_init();
    bool display_ok = (ssd1306_driver_init() == SSD1306_OK);
    s_now = 5000u;
    blink_app_init(s_now, true);
    ui_init(s_now, display_ok);
}

/* Conta i trasferimenti "dati" (control byte 0x40) registrati dal mock */
static unsigned data_writes(void)
{
    unsigned n = 0;
    for (unsigned i = 0; i < hal_i2c_mock_write_count(); i++) {
        const HalI2cMockWrite *w = hal_i2c_mock_get_write(i);
        if (w != 0 && w->data[0] == 0x40) n++;
    }
    return n;
}

static void test_first_screen_sends_one_page_per_tick(void)
{
    setup(true);
    run_for(1u);
    CHECK_EQ(1u, data_writes());          /* mai piu' di una pagina per giro di loop */
    run_for(7u);
    CHECK_EQ(8u, data_writes());          /* dopo 8 giri lo schermo e' completo */
}

static void test_static_screen_sends_nothing_more(void)
{
    setup(true);
    run_for(50u);
    unsigned after_first = hal_i2c_mock_write_count();
    run_for(1000u);                       /* stesso stato, stesso potenziometro */
    CHECK_EQ(after_first, hal_i2c_mock_write_count());
}

static void test_missing_display_does_not_stop_blinking(void)
{
    setup(false);
    CHECK(!ui_display_available());
    run_for(1000u);
    CHECK(hal_gpio_mock_edge_count(PIN_LD2) >= 19u);
}

static void test_display_unplugged_then_replugged(void)
{
    setup(true);
    run_for(50u);
    CHECK(ui_display_available());

    hal_i2c_mock_set_fail(true);                     /* staccato */
    hal_adc_mock_set_value(1u, 4095u);               /* forza un ridisegno */
    run_for(UI_REFRESH_MS + 20u);
    CHECK(!ui_display_available());
    CHECK(hal_gpio_mock_edge_count(PIN_LD2) > 0u);   /* il LED intanto lampeggia */

    hal_i2c_mock_set_fail(false);                    /* ricollegato */
    run_for(UI_RETRY_MS + 20u);
    CHECK(ui_display_available());
}

int main(void)
{
    RUN_TEST(test_first_screen_sends_one_page_per_tick);
    RUN_TEST(test_static_screen_sends_nothing_more);
    RUN_TEST(test_missing_display_does_not_stop_blinking);
    RUN_TEST(test_display_unplugged_then_replugged);
    return TEST_SUMMARY();
}

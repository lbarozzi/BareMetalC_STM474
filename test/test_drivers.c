/*
 * test_drivers.c -- test dei driver con la HAL mock (guida par. 32.3:
 * "Drivers: decodifica protocolli, gestione errori -- mock: HAL").
 */
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "hal_gpio_mock.h"
#include "hal_adc_mock.h"
#include "unit_test.h"

#define PIN_LD2  GPIO_PIN(GPIO_PORT_A, 5)
#define PIN_POT  GPIO_PIN(GPIO_PORT_A, 0)
#define PIN_B1   GPIO_PIN(GPIO_PORT_C, 13)

static void setup(void)
{
    hal_gpio_mock_reset();
    hal_adc_mock_reset();
}

static void test_led_init_configures_pa5_low(void)
{
    setup();
    CHECK_EQ(LED_OK, led_driver_init());
    CHECK(hal_gpio_mock_is_configured(PIN_LD2));
    CHECK_EQ(GPIO_MODE_OUTPUT, hal_gpio_mock_get_mode(PIN_LD2));
    CHECK_EQ(GPIO_PIN_LOW, hal_gpio_mock_read_output(PIN_LD2));
}

static void test_led_toggle_and_set(void)
{
    setup();
    led_driver_init();
    led_driver_toggle(LED_STATUS);
    CHECK_EQ(GPIO_PIN_HIGH, hal_gpio_mock_read_output(PIN_LD2));
    led_driver_set(LED_STATUS, false);
    CHECK_EQ(GPIO_PIN_LOW, hal_gpio_mock_read_output(PIN_LD2));
}

static void test_led_rejects_invalid_id(void)
{
    setup();
    CHECK_EQ(LED_ERR_PARAM, led_driver_toggle(LED_COUNT));
}

static void test_pot_reads_channel_1_on_analog_pa0(void)
{
    setup();
    CHECK_EQ(POT_OK, pot_driver_init());
    CHECK_EQ(GPIO_MODE_ANALOG, hal_gpio_mock_get_mode(PIN_POT));
    hal_adc_mock_set_value(1u, 1234u);
    uint16_t raw = 0;
    CHECK_EQ(POT_OK, pot_driver_read_raw(&raw));
    CHECK_EQ(1234u, raw);
}

static void test_pot_reports_hw_errors(void)
{
    setup();
    hal_adc_mock_set_init_fail(true);
    CHECK_EQ(POT_ERR_HW, pot_driver_init());

    setup();
    pot_driver_init();
    hal_adc_mock_set_fail(true);
    uint16_t raw;
    CHECK_EQ(POT_ERR_HW, pot_driver_read_raw(&raw));
    CHECK_EQ(POT_ERR_PARAM, pot_driver_read_raw(0));
}

static void test_button_is_active_high(void)
{
    setup();
    button_driver_init();
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_LOW);
    CHECK(!button_driver_is_pressed(BUTTON_USER));
    hal_gpio_mock_set_input(PIN_B1, GPIO_PIN_HIGH);
    CHECK(button_driver_is_pressed(BUTTON_USER));
}

int main(void)
{
    RUN_TEST(test_led_init_configures_pa5_low);
    RUN_TEST(test_led_toggle_and_set);
    RUN_TEST(test_led_rejects_invalid_id);
    RUN_TEST(test_pot_reads_channel_1_on_analog_pa0);
    RUN_TEST(test_pot_reports_hw_errors);
    RUN_TEST(test_button_is_active_high);
    return TEST_SUMMARY();
}

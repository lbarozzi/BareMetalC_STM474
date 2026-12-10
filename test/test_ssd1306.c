/*
 * test_ssd1306.c -- test del driver SSD1306 con la HAL I2C mock:
 * verifichiamo i BYTE che andrebbero sul bus, senza display.
 */
#include "ssd1306_driver.h"
#include "hal_i2c_mock.h"
#include "unit_test.h"

static void test_not_found_without_device(void)
{
    hal_i2c_mock_reset();
    CHECK_EQ(SSD1306_ERR_NOT_FOUND, ssd1306_driver_init());
    CHECK_EQ(0u, ssd1306_driver_address());
    CHECK_EQ(0u, hal_i2c_mock_write_count());
}

static void test_init_sequence_at_primary_address(void)
{
    hal_i2c_mock_reset();
    hal_i2c_mock_add_device(0x3C);
    CHECK_EQ(SSD1306_OK, ssd1306_driver_init());
    CHECK_EQ(0x3C, ssd1306_driver_address());

    const HalI2cMockWrite *w = hal_i2c_mock_get_write(0);
    CHECK(w != 0);
    if (w == 0) return;
    CHECK_EQ(0x3C, w->addr7);
    CHECK_EQ(0x00, w->data[0]);           /* control byte: comandi */
    CHECK_EQ(0xAE, w->data[1]);           /* primo comando: display OFF */
    CHECK_EQ(0xAF, w->data[w->len - 1]);  /* ultimo comando: display ON */

    int charge_pump_on = 0;               /* 0x8D 0x14: senza, a 3.3 V lo schermo resta nero */
    for (unsigned i = 1; i + 1 < w->len; i++) {
        if (w->data[i] == 0x8D && w->data[i + 1] == 0x14) charge_pump_on = 1;
    }
    CHECK(charge_pump_on);
}

static void test_falls_back_to_secondary_address(void)
{
    hal_i2c_mock_reset();
    hal_i2c_mock_add_device(0x3D);
    CHECK_EQ(SSD1306_OK, ssd1306_driver_init());
    CHECK_EQ(0x3D, ssd1306_driver_address());
}

static void test_write_page_sends_window_then_data(void)
{
    hal_i2c_mock_reset();
    hal_i2c_mock_add_device(0x3C);
    ssd1306_driver_init();
    unsigned before = hal_i2c_mock_write_count();

    uint8_t data[SSD1306_WIDTH];
    for (unsigned i = 0; i < SSD1306_WIDTH; i++) data[i] = (uint8_t)i;
    CHECK_EQ(SSD1306_OK, ssd1306_driver_write_page(5, data));
    CHECK_EQ(before + 2u, hal_i2c_mock_write_count());

    const HalI2cMockWrite *win = hal_i2c_mock_get_write(before);
    const uint8_t expected_win[] = { 0x00, 0x21, 0, 127, 0x22, 5, 5 };
    CHECK_EQ(sizeof expected_win, win->len);
    for (unsigned i = 0; i < sizeof expected_win; i++) CHECK_EQ(expected_win[i], win->data[i]);

    const HalI2cMockWrite *dat = hal_i2c_mock_get_write(before + 1u);
    CHECK_EQ(129, dat->len);
    CHECK_EQ(0x40, dat->data[0]);         /* control byte: dati */
    CHECK_EQ(0, dat->data[1]);
    CHECK_EQ(127, dat->data[128]);
}

static void test_write_page_rejects_bad_input(void)
{
    hal_i2c_mock_reset();
    uint8_t data[SSD1306_WIDTH] = {0};
    CHECK_EQ(SSD1306_ERR_NOT_FOUND, ssd1306_driver_init());
    CHECK_EQ(SSD1306_ERR_NOT_READY, ssd1306_driver_write_page(0, data));

    hal_i2c_mock_add_device(0x3C);
    ssd1306_driver_init();
    CHECK_EQ(SSD1306_ERR_PARAM, ssd1306_driver_write_page(8, data));
    CHECK_EQ(SSD1306_ERR_PARAM, ssd1306_driver_write_page(0, 0));
}

static void test_bus_error_is_reported(void)
{
    hal_i2c_mock_reset();
    hal_i2c_mock_add_device(0x3C);
    ssd1306_driver_init();
    hal_i2c_mock_set_fail(true);          /* display staccato a caldo */
    uint8_t data[SSD1306_WIDTH] = {0};
    CHECK_EQ(SSD1306_ERR_BUS, ssd1306_driver_write_page(0, data));
}

int main(void)
{
    RUN_TEST(test_not_found_without_device);
    RUN_TEST(test_init_sequence_at_primary_address);
    RUN_TEST(test_falls_back_to_secondary_address);
    RUN_TEST(test_write_page_sends_window_then_data);
    RUN_TEST(test_write_page_rejects_bad_input);
    RUN_TEST(test_bus_error_is_reported);
    return TEST_SUMMARY();
}

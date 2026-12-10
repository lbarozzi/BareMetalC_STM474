/*
 * test_ui.c -- test su PC della UI con un display FINTO (UiIo).
 * Il display finto conta le pagine ricevute e ne conserva una copia.
 */
#include <string.h>
#include "unit_test.h"
#include "ui.h"
#include "gfx.h"

static uint32_t  fake_now;
static int       fake_pages_written;
static HalStatus fake_write_status;
static uint8_t   fake_screen[GFX_PAGES][GFX_WIDTH];

static HalStatus fake_write_page(uint8_t page, const uint8_t *data)
{
    if (fake_write_status == HAL_OK) {
        fake_pages_written++;
        memcpy(fake_screen[page], data, GFX_WIDTH);
    }
    return fake_write_status;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static const UiIo fake_io = {
    .write_page = fake_write_page,
    .get_ms     = fake_get_ms,
};

static void setup(bool display_ok)
{
    fake_now           = 1000u;
    fake_pages_written = 0;
    fake_write_status  = HAL_OK;
    memset(fake_screen, 0, sizeof fake_screen);
    CHECK_EQ(HAL_OK, ui_init(&fake_io, display_ok));
}

static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        ui_step();
    }
}

static void test_init_rejects_missing_functions(void)
{
    UiIo incomplete = fake_io;
    incomplete.write_page = 0;
    CHECK_EQ(HAL_ERR_PARAM, ui_init(&incomplete, true));
}

static void test_screen_reaches_the_display(void)
{
    setup(true);
    run_for(1);
    for (uint8_t p = 0; p < GFX_PAGES; p++) {
        CHECK(memcmp(fake_screen[p], gfx_get_page(p), GFX_WIDTH) == 0);
    }
}

static void test_no_display_no_writes(void)
{
    setup(false);
    run_for(1000);
    CHECK_EQ(0, fake_pages_written);
}

static void test_full_refresh_every_period(void)
{
    setup(true);
    run_for(1000);
    /* PASSO 22: 5 ridisegni al secondo x 8 pagine, anche se nulla e' cambiato */
    CHECK_EQ((1000 / UI_REFRESH_MS) * GFX_PAGES, fake_pages_written);
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_screen_reaches_the_display);
    RUN_TEST(test_no_display_no_writes);
    RUN_TEST(test_full_refresh_every_period);
    return TEST_SUMMARY();
}

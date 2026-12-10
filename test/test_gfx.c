/*
 * test_gfx.c -- test su PC del servizio grafico (logica pura, guida par. 32.3).
 */
#include "gfx.h"
#include "font5x7.h"
#include "unit_test.h"

static void test_pixel_set_and_clear(void)
{
    gfx_clear();
    gfx_set_pixel(10, 20, true);
    CHECK(gfx_get_pixel(10, 20));
    gfx_set_pixel(10, 20, false);
    CHECK(!gfx_get_pixel(10, 20));
}

static void test_pixel_lands_in_the_right_byte(void)
{
    gfx_clear();
    gfx_set_pixel(3, 20, true);           /* riga 20 -> pagina 2, bit 20 % 8 = 4 */
    CHECK_EQ(1u << 4, gfx_get_page(2)[3]);
    CHECK_EQ(0, gfx_get_page(1)[3]);
}

static void test_out_of_screen_is_clipped(void)
{
    gfx_clear();
    gfx_set_pixel(-1, 0, true);           /* con i sanitizer, un accesso fuori array farebbe fallire il test */
    gfx_set_pixel(128, 0, true);
    gfx_set_pixel(0, 64, true);
    gfx_text(124, 60, "WWW");             /* testo che esce dallo schermo */
    CHECK(!gfx_get_pixel(-1, 0));
    CHECK(gfx_get_page(8) == 0);
}

static void test_text_draws_glyph_columns(void)
{
    gfx_clear();
    int end = gfx_text(0, 0, "1");
    CHECK_EQ(6, end);
    /* '1' = {0x00,0x42,0x7F,0x40,0x00}: colonna 2 tutta accesa (righe 0..6) */
    for (int row = 0; row < 7; row++) {
        CHECK(gfx_get_pixel(2, row));
    }
    CHECK(!gfx_get_pixel(0, 3));          /* colonna 0 vuota */
    CHECK(!gfx_get_pixel(5, 3));          /* colonna di spaziatura */
}

static void test_lowercase_renders_as_uppercase(void)
{
    CHECK(font5x7_glyph('m') == font5x7_glyph('M'));
    CHECK(font5x7_glyph('~') == font5x7_glyph('?'));
}

static void test_bar_fill_is_proportional(void)
{
    gfx_clear();
    gfx_bar(0, 0, 104, 10, 50u, 100u);    /* interno 100 px: meta' = 50 px */
    CHECK(gfx_get_pixel(2 + 49, 5));      /* ultimo pixel pieno */
    CHECK(!gfx_get_pixel(2 + 50, 5));     /* primo vuoto */
    CHECK(gfx_get_pixel(103, 5));         /* bordo destro */
}

static void test_rect_partly_off_screen_is_clipped(void)
{
    gfx_clear();
    gfx_fill_rect(120, 60, 50, 50, true);
    CHECK(gfx_get_pixel(127, 63));
}

static void drain(void)
{
    uint8_t page;
    const uint8_t *data;
    while (gfx_next_changed_page(&page, &data)) {
    }
}

static void test_only_changed_pages_are_reported(void)
{
    uint8_t page;
    const uint8_t *data;
    gfx_clear();
    gfx_invalidate();
    int first = 0;
    while (gfx_next_changed_page(&page, &data)) first++;
    CHECK_EQ(8, first);                   /* dopo gfx_invalidate si invia tutto */

    CHECK(!gfx_next_changed_page(&page, &data));   /* niente di nuovo */

    gfx_set_pixel(0, 20, true);           /* riga 20 -> pagina 2 */
    CHECK(gfx_next_changed_page(&page, &data));
    CHECK_EQ(2, page);
    CHECK_EQ(1u << 4, data[0]);           /* 20 % 8 = bit 4 */
    CHECK(!gfx_next_changed_page(&page, &data));

    gfx_clear();                          /* ridisegno identico: nessun invio */
    gfx_set_pixel(0, 20, true);
    CHECK(!gfx_next_changed_page(&page, &data));
}

static void test_all_white_page_is_sent_after_invalidate(void)
{
    uint8_t page;
    const uint8_t *data;
    gfx_clear();
    gfx_fill_rect(0, 0, 128, 8, true);    /* pagina 0 tutta a 0xFF */
    drain();
    gfx_invalidate();
    CHECK(gfx_next_changed_page(&page, &data));
    CHECK_EQ(0, page);                    /* anche se uguale alla copia, va reinviata */
}

int main(void)
{
    RUN_TEST(test_pixel_set_and_clear);
    RUN_TEST(test_pixel_lands_in_the_right_byte);
    RUN_TEST(test_out_of_screen_is_clipped);
    RUN_TEST(test_text_draws_glyph_columns);
    RUN_TEST(test_lowercase_renders_as_uppercase);
    RUN_TEST(test_bar_fill_is_proportional);
    RUN_TEST(test_rect_partly_off_screen_is_clipped);
    RUN_TEST(test_only_changed_pages_are_reported);
    RUN_TEST(test_all_white_page_is_sent_after_invalidate);
    return TEST_SUMMARY();
}

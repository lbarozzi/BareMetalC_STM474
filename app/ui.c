/*
 * ui.c -- vedi ui.h.
 * Livello: Application. Usa Services (gfx) e Drivers (ssd1306, board), mai la HAL.
 */
#include "ui.h"
#include "blink_app.h"       /* Application */
#include "gfx.h"             /* Services */
#include "ssd1306_driver.h"  /* Drivers */
#include "board.h"           /* Drivers */
#include "pot_driver.h"      /* Drivers: solo per POT_RAW_MAX */

#ifndef FW_VERSION
#define FW_VERSION "?"
#endif

/* Righe della schermata (y in pixel, font alto 7) */
#define ROW_TITLE    0
#define ROW_STATE   13
#define ROW_INTERV  23
#define ROW_POT     33
#define ROW_BAR     43
#define BAR_HEIGHT  10
#define ROW_RESET   56
#define COL_VALUE   48           /* colonna dei valori: 8 caratteri dopo l'etichetta */

static bool     s_available;
static uint32_t s_last_draw_ms;
static uint32_t s_last_retry_ms;
static char     s_reset_text[22];

/* ── Formattazione senza printf (newlib printf: +20 KB di flash, non rientrante) ── */

static char *put_str(char *dst, const char *src)
{
    while (*src != '\0') *dst++ = *src++;
    *dst = '\0';
    return dst;
}

static char *put_u32(char *dst, uint32_t v)
{
    char tmp[10];
    int n = 0;
    do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v != 0u);
    while (n > 0) *dst++ = tmp[--n];
    *dst = '\0';
    return dst;
}

static char *put_hex32(char *dst, uint32_t v)
{
    for (int shift = 28; shift >= 0; shift -= 4) {
        *dst++ = "0123456789ABCDEF"[(v >> shift) & 0xFu];
    }
    *dst = '\0';
    return dst;
}

static void build_reset_text(void)
{
    BoardResetReason reason = board_reset_reason();
    char *p = put_str(s_reset_text, "RST: ");
    p = put_str(p, board_reset_reason_str(reason));
    if (reason == BOARD_RESET_FAULT) {
        p = put_str(p, "@");                    /* "RST: FAULT@08000D12" -> cercare l'indirizzo nel .map */
        (void)put_hex32(p, board_last_fault_pc());
    }
}

/* ── Disegno ─────────────────────────────────────────────────────────── */

static void draw_screen(void)
{
    char buf[12];
    gfx_clear();

    int x = gfx_text(0, ROW_TITLE, "LAB4 BLINK V");
    gfx_text(x, ROW_TITLE, FW_VERSION);
    gfx_fill_rect(0, 9, (int)GFX_WIDTH, 1, true);

    gfx_text(0, ROW_STATE, "STATO:");
    gfx_text(COL_VALUE, ROW_STATE, blink_app_state_str(blink_app_get_state()));

    gfx_text(0, ROW_INTERV, "INTERV:");
    char *end = put_u32(buf, blink_app_get_interval_ms());
    (void)put_str(end, " MS");
    gfx_text(COL_VALUE, ROW_INTERV, buf);

    gfx_text(0, ROW_POT, "POT:");
    (void)put_u32(buf, blink_app_get_pot_raw());
    gfx_text(COL_VALUE, ROW_POT, buf);

    gfx_bar(0, ROW_BAR, (int)GFX_WIDTH, BAR_HEIGHT, blink_app_get_pot_raw(), POT_RAW_MAX);

    gfx_text(0, ROW_RESET, s_reset_text);
}

/* ── API ─────────────────────────────────────────────────────────────── */

void ui_init(uint32_t now_ms, bool display_ok)
{
    s_available = display_ok;
    s_last_draw_ms = now_ms - UI_REFRESH_MS;     /* primo disegno subito */
    s_last_retry_ms = now_ms;
    build_reset_text();
    gfx_init();
}

void ui_tick(uint32_t now_ms)
{
    if (!s_available) {
        if ((now_ms - s_last_retry_ms) >= UI_RETRY_MS) {
            s_last_retry_ms = now_ms;
            if (ssd1306_driver_init() == SSD1306_OK) {
                s_available = true;
                gfx_init();                      /* display appena acceso: va ridisegnato tutto */
            }
        }
        return;
    }

    if ((now_ms - s_last_draw_ms) >= UI_REFRESH_MS) {
        s_last_draw_ms = now_ms;
        draw_screen();                           /* solo RAM: veloce */
    }

    /* Una pagina (129 byte, ~3 ms a 400 kHz) per giro: il super-loop non si blocca */
    uint8_t page;
    const uint8_t *data;
    if (gfx_next_changed_page(&page, &data)) {
        if (ssd1306_driver_write_page(page, data) != SSD1306_OK) {
            s_available = false;                 /* display staccato: si riprova piu' tardi */
            s_last_retry_ms = now_ms;
        }
    }
}

bool ui_display_available(void)
{
    return s_available;
}

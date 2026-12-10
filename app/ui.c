/*
 * ui.c -- implementazione di ui.h.
 * Livello: Application. Usa blink_app (getter) e il servizio gfx;
 * il display lo raggiunge solo attraverso UiIo.
 */
#include "ui.h"
#include "blink_app.h"
#include "blink_rate.h"
#include "gfx.h"

/* Righe della schermata (y in pixel; il font e' alto 7) */
#define ROW_TITLE    0
#define ROW_STATE   13
#define ROW_PERIOD  23
#define ROW_POT     33
#define ROW_BAR     43
#define BAR_HEIGHT  10
#define ROW_TIMING  56
#define COL_VALUE   54           /* colonna dei valori: 9 caratteri dopo l'etichetta */

static const UiIo *io;
static bool        available;
static uint32_t    t_draw;
static uint32_t    t_retry;      /* PASSO 23: ultimo tentativo di ricollegamento */
static uint32_t    max_step_ms;  /* tempo massimo speso in ui_step() */

/* ---- Numeri in testo senza printf (printf di newlib: +20 KB di flash) ---- */

static char *put_str(char *dst, const char *src)
{
    while (*src != '\0') {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

static char *put_u32(char *dst, uint32_t v)
{
    char tmp[10];
    int n = 0;
    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    while (n > 0) {
        *dst++ = tmp[--n];
    }
    *dst = '\0';
    return dst;
}

/* ---- Disegno: solo RAM, velocissimo ---- */

static void draw_screen(void)
{
    char buf[16];
    gfx_clear();

    gfx_text(0, ROW_TITLE, "LAB4 BLINK");
    gfx_fill_rect(0, 9, (int)GFX_WIDTH, 1, true);

    gfx_text(0, ROW_STATE, "STATO:");
    gfx_text(COL_VALUE, ROW_STATE, blink_app_state_name(blink_app_get_state()));

    gfx_text(0, ROW_PERIOD, "PERIODO:");
    (void)put_str(put_u32(buf, blink_app_get_period_ms()), " MS");
    gfx_text(COL_VALUE, ROW_PERIOD, buf);

    gfx_text(0, ROW_POT, "POT:");
    (void)put_u32(buf, blink_app_get_pot_value());
    gfx_text(COL_VALUE, ROW_POT, buf);

    gfx_bar(0, ROW_BAR, (int)GFX_WIDTH, BAR_HEIGHT, blink_app_get_pot_value(), ADC_FULL_SCALE);

    gfx_text(0, ROW_TIMING, "UI MAX:");
    (void)put_str(put_u32(buf, max_step_ms), " MS");
    gfx_text(COL_VALUE, ROW_TIMING, buf);
}

/* ---- API ---- */

HalStatus ui_init(const UiIo *ui_io, bool display_ok)
{
    if (ui_io == 0 || ui_io->write_page == 0 || ui_io->get_ms == 0 || ui_io->reconnect == 0) {
        return HAL_ERR_PARAM;
    }
    io          = ui_io;
    available   = display_ok;
    t_draw      = io->get_ms() - UI_REFRESH_MS;   /* primo disegno subito */
    t_retry     = io->get_ms();
    max_step_ms = 0u;
    gfx_invalidate();                    /* al primo giro il display va riempito tutto */
    return HAL_OK;
}

void ui_step(void)
{
    uint32_t start = io->get_ms();

    if (!available) {
        /* PASSO 23: display assente o staccato -> ogni tanto si riprova */
        if ((start - t_retry) >= UI_RETRY_MS) {
            t_retry = start;
            if (io->reconnect() == HAL_OK) {
                available = true;
                gfx_invalidate();            /* il display riparte vuoto: va ridisegnato tutto */
            }
        }
        return;
    }

    if ((start - t_draw) >= UI_REFRESH_MS) {
        t_draw = start;
        draw_screen();                       /* solo RAM: microsecondi */
    }

    /* PASSO 23: al massimo UNA pagina (129 byte, ~3 ms a 400 kHz) per giro,
       e solo se e' cambiata. Il super-loop non resta mai fermo a lungo. */
    uint8_t page;
    const uint8_t *data;
    if (gfx_next_changed_page(&page, &data)) {
        if (io->write_page(page, data) != HAL_OK) {
            available = false;               /* display staccato: si riprovera' tra UI_RETRY_MS */
            t_retry   = start;
        }
    }

    uint32_t elapsed = io->get_ms() - start;
    if (elapsed > max_step_ms) {
        max_step_ms = elapsed;
    }
}

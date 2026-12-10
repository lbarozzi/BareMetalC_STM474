/*
 * main.c  --  Nucleo-G474RE: lampeggio LED con periodo impostato dal potenziometro.
 *
 * main.c fa solo due cose (guida par. 27 e 29):
 *   1. inizializza i livelli nell'ordine giusto (dal basso verso l'alto)
 *   2. esegue il super-loop non bloccante
 * Non contiene logica, pin, canali o registri.
 */

#include <stdbool.h>
#include "board.h"           /* Drivers */
#include "led_driver.h"      /* Drivers */
#include "pot_driver.h"      /* Drivers */
#include "button_driver.h"   /* Drivers */
#include "ssd1306_driver.h"  /* Drivers */
#include "blink_app.h"       /* Application */
#include "ui.h"              /* Application */

#define WATCHDOG_TIMEOUT_MS  500u   /* un giro del super-loop dura ~1 ms: margine x500 */

/* Identificativo del firmware leggibile nel binario (FW_VERSION arriva da CMake) */
__attribute__((used, section(".fw_id"))) static const char k_fw_id[] = "nucleo474_blink v" FW_VERSION;

int main(void)
{
    /* ═══ Inizializzazione (guida par. 29.1) ═══ */
    bool hw_ok = true;
    hw_ok &= (board_init()         == BOARD_OK);    /* fase 1: HAL (clock, tick) */
    hw_ok &= (led_driver_init()    == LED_OK);      /* fase 2: driver */
    hw_ok &= (button_driver_init() == BUTTON_OK);
    hw_ok &= (pot_driver_init()    == POT_OK);      /* fase 3: l'init dell'ADC fa da self-test */
    /* Il display NON entra in hw_ok: senza display il dispositivo funziona lo stesso */
    bool display_ok = (ssd1306_driver_init() == SSD1306_OK);
    blink_app_init(board_millis(), hw_ok);          /* fase 5: applicazione (FAULT se !hw_ok) */
    ui_init(board_millis(), display_ok);
    (void)board_watchdog_start(WATCHDOG_TIMEOUT_MS);/* fase 6: watchdog per ultimo */

    /* ═══ Super-loop: un giro ogni millisecondo ═══ */
    while (1) {
        uint32_t now = board_millis();
        blink_app_tick(now);              /* input -> logica -> output: prima il critico */
        ui_tick(now);                     /* poi il non critico: al massimo ~3 ms di I2C */
        board_watchdog_feed();            /* se il loop si blocca, il watchdog resetta [NO-12] */
        board_idle();                     /* sleep fino al prossimo tick */
    }
}

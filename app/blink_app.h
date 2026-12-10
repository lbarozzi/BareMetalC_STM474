/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c. main.c resta il "quadro elettrico":
 * accende le cose nell'ordine giusto e fa girare il loop.
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

/** Inizializza driver e stato dell'applicazione. */
void blink_app_init(void);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

#endif /* BLINK_APP_H */

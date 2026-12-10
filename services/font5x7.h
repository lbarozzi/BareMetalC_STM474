/*
 * font5x7.h -- font bitmap 5x7 per caratteri ASCII da ' ' a 'Z'.
 * Livello: Services (dati costanti in flash, guida par. 3.1).
 * Le minuscole vengono disegnate come maiuscole.
 */
#ifndef FONT5X7_H
#define FONT5X7_H

#include <stdint.h>

#define FONT5X7_WIDTH    5u
#define FONT5X7_HEIGHT   7u
#define FONT5X7_FIRST   ' '
#define FONT5X7_LAST    'Z'

/** 5 colonne del carattere (bit 0 = riga in alto). Carattere sconosciuto -> '?'. */
const uint8_t *font5x7_glyph(char c);

#endif /* FONT5X7_H */

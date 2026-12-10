/*
 * debounce.h -- filtro anti-rimbalzo per ingressi digitali.
 * Livello: Services (guida par. 7): logica pura, testabile sul PC.
 *
 * PASSO 17: un pulsante meccanico "rimbalza" per qualche ms quando lo si preme:
 * senza filtro, una pressione verrebbe contata come 3-4 pressioni.
 *
 * Come AdcFilter, lo stato e' una struct posseduta da chi la usa: ogni
 * pulsante ha la SUA istanza, allocata staticamente senza malloc
 * (guida par. 14.4). I campi vanno usati solo tramite le funzioni.
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t required;   /**< campioni uguali consecutivi per accettare un cambio */
    uint8_t count;
    bool    stable;     /**< stato stabile attuale */
    bool    candidate;
} Debounce;

/** required: es. 3 campioni a 10 ms = 30 ms di stabilita'. */
void debounce_init(Debounce *d, uint8_t required, bool initial);

/**
 * Aggiunge un campione grezzo. Ritorna true UNA sola volta, nel momento
 * in cui lo stato stabile passa da "rilasciato" a "premuto".
 */
bool debounce_update(Debounce *d, bool raw);

/** Stato stabile corrente. */
bool debounce_is_pressed(const Debounce *d);

#endif /* DEBOUNCE_H */

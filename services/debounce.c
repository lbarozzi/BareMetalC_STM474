/*
 * debounce.c -- vedi debounce.h.
 * Livello: Services (logica pura, nessun include di HAL o driver).
 */
#include "debounce.h"

void debounce_init(Debounce *d, uint8_t required, bool initial)
{
    d->required  = (required == 0u) ? 1u : required;
    d->count     = 0u;
    d->stable    = initial;
    d->candidate = initial;
}

bool debounce_update(Debounce *d, bool raw)
{
    if (raw == d->stable) {
        d->count = 0u;                 /* nessun cambiamento in corso */
        return false;
    }
    if (raw != d->candidate) {
        d->candidate = raw;            /* inizia a contare un nuovo possibile cambio */
        d->count = 0u;
    }
    d->count++;
    if (d->count >= d->required) {
        d->stable = raw;
        d->count = 0u;
        return d->stable;              /* fronte di pressione: true solo se ora e' premuto */
    }
    return false;
}

bool debounce_is_pressed(const Debounce *d)
{
    return d->stable;
}

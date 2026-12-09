/*
 * hal_common.h -- tipi comuni a tutta la HAL.
 * Livello: HAL (interfaccia, identica per tutte le piattaforme).
 */
#ifndef HAL_COMMON_H
#define HAL_COMMON_H

/** Esito di ogni funzione HAL che fa I/O (guida par. 19.1, principio 5). */
typedef enum {
    HAL_OK = 0,          /**< operazione riuscita */
    HAL_ERR_PARAM,       /**< parametro non valido (pin, canale, ...) */
    HAL_ERR_TIMEOUT,     /**< la periferica non ha risposto in tempo */
    HAL_ERR_NACK,        /**< I2C: il dispositivo non ha risposto (ACK mancante) */
    HAL_ERR_BUS,         /**< errore di bus/periferica */
} HalStatus;

#endif /* HAL_COMMON_H */

/*
 * hal_common.h -- tipi comuni a tutta la HAL.
 * Livello: HAL.
 *
 * PASSO 08: ogni funzione HAL che fa I/O restituisce un esito
 * (guida par. 19.1, principio 5) con un enum tipizzato (guida par. 34.2).
 */
#ifndef HAL_COMMON_H
#define HAL_COMMON_H

typedef enum {
    HAL_OK = 0,          /**< operazione riuscita */
    HAL_ERR_PARAM,       /**< parametro non valido (pin, canale, puntatore nullo) */
    HAL_ERR_TIMEOUT,     /**< la periferica non ha risposto in tempo */
    HAL_ERR_NOT_READY,   /**< periferica non inizializzata */
    HAL_ERR_NACK,        /**< PASSO 19: il dispositivo I2C non ha risposto (assente o indirizzo sbagliato) */
    HAL_ERR_BUS,         /**< PASSO 19: bus non utilizzabile */
} HalStatus;

#endif /* HAL_COMMON_H */

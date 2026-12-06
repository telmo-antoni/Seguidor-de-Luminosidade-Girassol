#pragma once

#include <stdbool.h>
#include "io.h"

// Estrutura que reflete o estado completo do rastreador solar
typedef struct {
    int angulo_horizontal;
    int angulo_vertical;
    int delta_horizontal;
    int delta_vertical;
    ldr_leituras_t ldr_filtrado;
    ldr_leituras_t ldr_bruto;
    bool sistema_estavel;
    bool wifi_conectado;
    bool mqtt_conectado;
} estado_sistema_t;

/**
 * @brief Inicializa o subsistema de controle e lanca a task de rastreamento do FreeRTOS.
 *        A malha de controle executa de forma totalmente autonoma e imune a falhas de rede (RF12).
 */
void controle_init(void);

/**
 * @brief Obtem uma copia segura do estado atual do sistema (thread-safe).
 * @param[out] dest Ponteiro para a estrutura de destino.
 */
void controle_obter_estado(estado_sistema_t *dest);

/**
 * @brief Atualiza as flags de conectividade de rede para fins de telemetria.
 */
void controle_atualizar_status_rede(bool wifi, bool mqtt);

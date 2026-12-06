#pragma once

#include <stdbool.h>

/**
 * @brief Inicializa o cliente MQTT oficial do ESP-IDF e lanca a task de telemetria periodica.
 */
void mqtt_app_start(void);

/**
 * @brief Informa se a conexao com o broker MQTT esta ativa.
 */
bool mqtt_esta_conectado(void);

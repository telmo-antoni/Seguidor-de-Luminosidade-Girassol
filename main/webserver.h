#pragma once

#include "esp_err.h"

/**
 * @brief Inicializa o servidor HTTP com Portal Cativo na porta 80.
 *        Permite ao usuario configurar SSID e Senha do Wi-Fi diretamente pelo navegador.
 */
esp_err_t webserver_iniciar(void);

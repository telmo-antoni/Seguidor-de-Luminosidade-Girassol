#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/**
 * @brief Inicializa a pilha Wi-Fi em modo simultaneo (SoftAP + Station) com Portal Cativo.
 *        - SoftAP: Cria a rede propria do ESP32 com IP 192.168.4.1.
 *        - Station: Conecta com roteador sem interromper os servos (RF12).
 */
void wifi_init_sta(void);

/**
 * @brief Informa se o ESP32 esta associado ao roteador Wi-Fi com IP valido.
 */
bool wifi_esta_conectado(void);

/**
 * @brief Salva na memoria flash NVS e conecta o ESP32 a uma nova rede configurada via Portal Web.
 */
esp_err_t wifi_conectar_nova_rede(const char *ssid, const char *pass);

/**
 * @brief Obtem o nome da rede (SSID) atualmente configurada.
 */
void wifi_obter_ssid_atual(char *dest, size_t max_len);

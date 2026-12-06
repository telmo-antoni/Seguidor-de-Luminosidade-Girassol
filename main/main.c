#include <stdio.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "io.h"
#include "controle.h"
#include "wifi.h"
#include "mqtt.h"

static const char *TAG = "app_main";

void app_main(void) {
    ESP_LOGI(TAG, "==========================================================");
    ESP_LOGI(TAG, "  SISTEMA SEGUIDOR DE LUMINOSIDADE SOLAR - ESP32 (DEVKIT V1)");
    ESP_LOGI(TAG, "  4 Sensores LDR (ADC1) + 2 Servos SG90 (LEDC PWM 50Hz)   ");
    ESP_LOGI(TAG, "==========================================================");

    // 1. Inicializacao da memoria flash NVS (necessaria para Wi-Fi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. Inicializacao dos pinos de hardware (ADC1 e PWM LEDC)
    io_init();

    // 3. Inicializacao do algoritmo de rastreamento local (RF01 a RF08, RNF01 a RNF05)
    // NOTA: A malha de controle comeca a rastrear IMEDIATAMENTE e nao depende da rede (RF12)
    controle_init();

    // 4. Inicializacao assincrona de conectividade de rede (RF09, RF10, RF11)
    wifi_init_sta();
    mqtt_app_start();

    ESP_LOGI(TAG, "Firmware inicializado com sucesso. Monitoramento local ativo.");
}

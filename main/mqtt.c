#include "mqtt.h"
#include "config_projeto.h"
#include "controle.h"
#include "wifi.h"
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "mqtt";
static esp_mqtt_client_handle_t s_client = NULL;
static volatile bool s_conectado = false;

bool mqtt_esta_conectado(void) {
    return s_conectado && wifi_esta_conectado();
}

static void evento_mqtt_handler(void *args, esp_event_base_t base, int32_t id, void *data) {
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        s_conectado = true;
        controle_atualizar_status_rede(wifi_esta_conectado(), true);
        ESP_LOGI(TAG, "Conectado ao broker MQTT: %s", MQTT_BROKER_URI);
        break;

    case MQTT_EVENT_DISCONNECTED:
        s_conectado = false;
        controle_atualizar_status_rede(wifi_esta_conectado(), false);
        ESP_LOGW(TAG, "Conexao MQTT perdida! O rastreamento local continua operando (RF12). Reconectando...");
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "Erro reportado pelo cliente MQTT.");
        break;

    default:
        break;
    }
}

static void task_telemetria_mqtt(void *arg) {
    char payload[32];
    estado_sistema_t est;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(PERIODO_TELEMETRIA_MS));

        controle_obter_estado(&est);

        // Identifica a orientacao descritiva dos eixos
        const char *ori_h = (est.angulo_horizontal > 95) ? "DIREITA" : (est.angulo_horizontal < 85) ? "ESQUERDA" : "CENTRO";
        const char *ori_v = (est.angulo_vertical > 95) ? "CIMA" : (est.angulo_vertical < 85) ? "BAIXO" : "CENTRO";

        // Apresenta informacao periodica no terminal com orientacoes e angulos dos servos
        ESP_LOGI(TAG, "ORIENTACAO SERVOS: Horiz=%3d° [%-8s] | Vert=%3d° [%-6s] | Estavel:%s | LDRs[S:%4d I:%4d E:%4d D:%4d] | Wi-Fi:%s MQTT:%s",
                 est.angulo_horizontal, ori_h,
                 est.angulo_vertical, ori_v,
                 est.sistema_estavel ? "SIM" : "AJUSTANDO",
                 est.ldr_filtrado.superior, est.ldr_filtrado.inferior,
                 est.ldr_filtrado.esquerda, est.ldr_filtrado.direita,
                 est.wifi_conectado ? "OK" : "OFF",
                 est.mqtt_conectado ? "OK" : "OFF");

        if (mqtt_esta_conectado() && s_client != NULL) {
            // 1. /aula/ldr/superior
            snprintf(payload, sizeof(payload), "%d", est.ldr_filtrado.superior);
            esp_mqtt_client_publish(s_client, TOPICO_LDR_SUPERIOR, payload, 0, 0, 0);

            // 2. /aula/ldr/inferior
            snprintf(payload, sizeof(payload), "%d", est.ldr_filtrado.inferior);
            esp_mqtt_client_publish(s_client, TOPICO_LDR_INFERIOR, payload, 0, 0, 0);

            // 3. /aula/ldr/esquerda
            snprintf(payload, sizeof(payload), "%d", est.ldr_filtrado.esquerda);
            esp_mqtt_client_publish(s_client, TOPICO_LDR_ESQUERDA, payload, 0, 0, 0);

            // 4. /aula/ldr/direita
            snprintf(payload, sizeof(payload), "%d", est.ldr_filtrado.direita);
            esp_mqtt_client_publish(s_client, TOPICO_LDR_DIREITA, payload, 0, 0, 0);

            // 5. /aula/servo/horizontal
            snprintf(payload, sizeof(payload), "%d", est.angulo_horizontal);
            esp_mqtt_client_publish(s_client, TOPICO_SERVO_HORIZ, payload, 0, 0, 0);

            // 6. /aula/servo/vertical
            snprintf(payload, sizeof(payload), "%d", est.angulo_vertical);
            esp_mqtt_client_publish(s_client, TOPICO_SERVO_VERT, payload, 0, 0, 0);
        }
    }
}

void mqtt_app_start(void) {
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
    };

    s_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!s_client) {
        ESP_LOGE(TAG, "Falha ao inicializar o cliente MQTT!");
        return;
    }

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, &evento_mqtt_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(s_client));

    // Lanca task de telemetria periodica (prioridade 3, inferior a task de controle de prioridade 5)
    xTaskCreate(task_telemetria_mqtt, "task_telemetria", 4096, NULL, 3, NULL);
}

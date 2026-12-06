#include "wifi.h"
#include "config_projeto.h"
#include "controle.h"
#include "dns_server.h"
#include "webserver.h"
#include <string.h>
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"

static const char *TAG = "wifi";
static volatile bool s_conectado = false;
static char s_ssid_atual[33] = {0};

bool wifi_esta_conectado(void) {
    return s_conectado;
}

void wifi_obter_ssid_atual(char *dest, size_t max_len) {
    if (!dest || max_len == 0) return;
    strncpy(dest, s_ssid_atual, max_len - 1);
    dest[max_len - 1] = '\0';
}

static esp_err_t salvar_nvs(const char *ssid, const char *pass) {
    nvs_handle_t h;
    esp_err_t err = nvs_open("wifi_cfg", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    nvs_set_str(h, "ssid", ssid);
    nvs_set_str(h, "pass", pass ? pass : "");
    nvs_commit(h);
    nvs_close(h);
    return ESP_OK;
}

static bool carregar_nvs(char *ssid, size_t max_s, char *pass, size_t max_p) {
    nvs_handle_t h;
    if (nvs_open("wifi_cfg", NVS_READONLY, &h) != ESP_OK) return false;

    size_t len_s = max_s;
    size_t len_p = max_p;
    esp_err_t e1 = nvs_get_str(h, "ssid", ssid, &len_s);
    esp_err_t e2 = nvs_get_str(h, "pass", pass, &len_p);
    nvs_close(h);

    return (e1 == ESP_OK && e2 == ESP_OK && strlen(ssid) > 0);
}

esp_err_t wifi_conectar_nova_rede(const char *ssid, const char *pass) {
    if (!ssid || strlen(ssid) == 0) return ESP_ERR_INVALID_ARG;

    ESP_LOGI(TAG, "Reconfigurando conexao Wi-Fi para: %s", ssid);
    salvar_nvs(ssid, pass);
    strncpy(s_ssid_atual, ssid, sizeof(s_ssid_atual) - 1);

    esp_wifi_disconnect();
    wifi_config_t wifi_sta_cfg = {0};
    strncpy((char *)wifi_sta_cfg.sta.ssid, ssid, sizeof(wifi_sta_cfg.sta.ssid) - 1);
    strncpy((char *)wifi_sta_cfg.sta.password, pass ? pass : "", sizeof(wifi_sta_cfg.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_sta_cfg));
    return esp_wifi_connect();
}

static void evento_wifi_handler(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START) {
        ESP_LOGI(TAG, "==========================================================");
        ESP_LOGI(TAG, ">>> PORTAL WI-FI DO ESP32 ATIVO! <<<");
        ESP_LOGI(TAG, "  Nome da Rede (SSID): %s", WIFI_AP_SSID);
        ESP_LOGI(TAG, "  Senha:               %s", WIFI_AP_PASS);
        ESP_LOGI(TAG, "  IP do Portal:        http://192.168.4.1");
        ESP_LOGI(TAG, "==========================================================");
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t *event = (wifi_event_ap_staconnected_t *)data;
        ESP_LOGI(TAG, "Aparelho conectou ao Wi-Fi do ESP32 (AID=%d)", event->aid);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t *event = (wifi_event_ap_stadisconnected_t *)data;
        ESP_LOGI(TAG, "Aparelho desconectou do Wi-Fi do ESP32 (AID=%d)", event->aid);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (strlen(s_ssid_atual) > 0 && strcmp(s_ssid_atual, "SUA_REDE_WIFI") != 0) {
            ESP_LOGI(TAG, "Tentando conectar ao roteador: %s", s_ssid_atual);
            esp_wifi_connect();
        } else {
            ESP_LOGI(TAG, "Aguardando configuracao de rede Wi-Fi via Portal Cativo (192.168.4.1)");
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_conectado = false;
        controle_atualizar_status_rede(false, false);
        if (strlen(s_ssid_atual) > 0 && strcmp(s_ssid_atual, "SUA_REDE_WIFI") != 0) {
            ESP_LOGW(TAG, "Conexao com roteador perdida! Reconectando...");
            esp_wifi_connect();
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Wi-Fi conectado com sucesso ao roteador! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_conectado = true;
        controle_atualizar_status_rede(true, false);
    }
}

void wifi_init_sta(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 1. Cria interface para o Ponto de Acesso proprio (SoftAP)
    esp_netif_t *netif_ap = esp_netif_create_default_wifi_ap();

    // 2. Configura a opcao DHCP 114 (Captive Portal Identification URL) para iOS/Android
    if (netif_ap) {
        const char *captive_url = "http://192.168.4.1/";
        esp_netif_dhcps_stop(netif_ap);
        esp_netif_dhcps_option(netif_ap, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, (void *)captive_url, strlen(captive_url));
        esp_netif_dhcps_start(netif_ap);
    }

    // 3. Cria interface para conexao como cliente em roteador externo (STA)
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg_init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg_init));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &evento_wifi_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &evento_wifi_handler, NULL));

    // Configuracao do Ponto de Acesso (SoftAP)
    wifi_config_t wifi_ap_cfg = {0};
    strncpy((char *)wifi_ap_cfg.ap.ssid, WIFI_AP_SSID, sizeof(wifi_ap_cfg.ap.ssid) - 1);
    wifi_ap_cfg.ap.ssid_len = strlen(WIFI_AP_SSID);
    strncpy((char *)wifi_ap_cfg.ap.password, WIFI_AP_PASS, sizeof(wifi_ap_cfg.ap.password) - 1);
    wifi_ap_cfg.ap.channel = WIFI_AP_CANAL;
    wifi_ap_cfg.ap.max_connection = WIFI_AP_MAX_CONN;
    wifi_ap_cfg.ap.authmode = (strlen(WIFI_AP_PASS) == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    // Carrega credenciais salvas em memoria flash NVS ou usa os valores padrao
    char sta_ssid[33] = {0};
    char sta_pass[65] = {0};
    if (carregar_nvs(sta_ssid, sizeof(sta_ssid), sta_pass, sizeof(sta_pass))) {
        ESP_LOGI(TAG, "Credenciais recuperadas da memoria flash (NVS): SSID='%s'", sta_ssid);
        strncpy(s_ssid_atual, sta_ssid, sizeof(s_ssid_atual) - 1);
    } else {
        strncpy(s_ssid_atual, WIFI_SSID_PADRAO, sizeof(s_ssid_atual) - 1);
        strncpy(sta_pass, WIFI_PASS_PADRAO, sizeof(sta_pass) - 1);
    }

    // Configuracao de conexao externa (Station)
    wifi_config_t wifi_sta_cfg = {0};
    strncpy((char *)wifi_sta_cfg.sta.ssid, s_ssid_atual, sizeof(wifi_sta_cfg.sta.ssid) - 1);
    strncpy((char *)wifi_sta_cfg.sta.password, sta_pass, sizeof(wifi_sta_cfg.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_sta_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    // 4. Inicia Servidor DNS de redirecionamento (Portal Cativo)
    dns_server_config_t dns_cfg = DNS_SERVER_CONFIG_SINGLE("*", "WIFI_AP_DEF");
    start_dns_server(&dns_cfg);

    // 5. Inicia Servidor Web HTTP na porta 80
    webserver_iniciar();

    ESP_LOGI(TAG, "Pilha de rede com Portal Cativo (AP+STA+DNS+HTTP) inicializada com sucesso!");
}

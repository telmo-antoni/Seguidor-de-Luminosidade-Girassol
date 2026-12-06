#include "webserver.h"
#include "wifi.h"
#include "controle.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static const char *TAG = "webserver";
static httpd_handle_t s_server = NULL;

static void url_decode(char *dst, const char *src, size_t dst_size) {
    size_t i = 0, j = 0;
    while (src[i] && j < dst_size - 1) {
        if (src[i] == '+') {
            dst[j++] = ' ';
            i++;
        } else if (src[i] == '%' && src[i + 1] && src[i + 2]) {
            char hex[3] = { src[i + 1], src[i + 2], 0 };
            dst[j++] = (char)strtol(hex, NULL, 16);
            i += 3;
        } else {
            dst[j++] = src[i++];
        }
    }
    dst[j] = '\0';
}

static bool get_form_param(const char *buf, const char *key, char *out, size_t max_out) {
    char search[64];
    snprintf(search, sizeof(search), "%s=", key);
    char *p = strstr(buf, search);
    if (!p) return false;
    p += strlen(search);
    char raw[128] = {0};
    size_t k = 0;
    while (*p && *p != '&' && k < sizeof(raw) - 1) {
        raw[k++] = *p++;
    }
    raw[k] = '\0';
    url_decode(out, raw, max_out);
    return true;
}

// Parte estatica superior da pagina inicial
static const char HTML_TOP[] =
    "<!DOCTYPE html>"
    "<html lang='pt-BR'>"
    "<head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>ESP32 Seguidor Solar</title>"
    "<style>"
    "* { box-sizing: border-box; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; }"
    "body { background: #f0f2f5; margin: 0; padding: 16px; display: flex; justify-content: center; }"
    ".card { background: #fff; width: 100%; max-width: 420px; border-radius: 16px; padding: 24px; box-shadow: 0 4px 14px rgba(0,0,0,0.1); }"
    "h2 { margin-top: 0; color: #1a73e8; text-align: center; font-size: 22px; }"
    "p.desc { color: #5f6368; font-size: 14px; text-align: center; margin-bottom: 20px; }"
    "label { font-size: 13px; font-weight: 600; color: #3c4043; display: block; margin-top: 14px; margin-bottom: 6px; }"
    "input[type=text], input[type=password] { width: 100%; padding: 12px; border: 1.5px solid #dadce0; border-radius: 8px; font-size: 15px; outline: none; }"
    "input[type=text]:focus, input[type=password]:focus { border-color: #1a73e8; }"
    "button { width: 100%; background: #1a73e8; color: white; border: none; padding: 14px; border-radius: 8px; font-size: 16px; font-weight: bold; margin-top: 22px; cursor: pointer; }"
    "button:active { background: #1557b0; }"
    ".status-box { background: #f8f9fa; border-radius: 10px; padding: 14px; margin-top: 22px; font-size: 13px; color: #3c4043; line-height: 1.6; }"
    ".status-title { font-weight: bold; margin-bottom: 8px; color: #202124; font-size: 14px; }"
    ".badge { display: inline-block; padding: 2px 8px; border-radius: 12px; font-size: 11px; font-weight: bold; }"
    ".badge-ok { background: #e6f4ea; color: #137333; }"
    ".badge-off { background: #feefe3; color: #c5221f; }"
    "</style>"
    "</head>"
    "<body>"
    "<div class='card'>"
    "<h2>🌞 Seguidor Solar ESP32</h2>"
    "<p class='desc'>Configure o Wi-Fi da sua casa ou celular (2.4 GHz) para habilitar a telemetria MQTT.</p>"
    "<form action='/salvar' method='POST'>"
    "<label for='ssid'>Nome da Rede Wi-Fi (SSID):</label>";

// Handler da pagina principal (GET /)
static esp_err_t root_get_handler(httpd_req_t *req) {
    estado_sistema_t est;
    controle_obter_estado(&est);

    char ssid_atual[33] = {0};
    wifi_obter_ssid_atual(ssid_atual, sizeof(ssid_atual));

    const char *ori_h = (est.angulo_horizontal > 95) ? "DIREITA" : (est.angulo_horizontal < 85) ? "ESQUERDA" : "CENTRO";
    const char *ori_v = (est.angulo_vertical > 95) ? "CIMA" : (est.angulo_vertical < 85) ? "BAIXO" : "CENTRO";

    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_sendstr_chunk(req, HTML_TOP);

    char chunk_form[512];
    snprintf(chunk_form, sizeof(chunk_form),
        "<input type='text' id='ssid' name='ssid' value='%s' placeholder='Ex: Minha_Casa_2.4G' required maxlength='32'>"
        "<label for='pass'>Senha da Rede:</label>"
        "<input type='password' id='pass' name='pass' placeholder='Digite a senha' maxlength='64'>"
        "<button type='submit'>Salvar e Conectar</button>"
        "</form>",
        ssid_atual
    );
    httpd_resp_sendstr_chunk(req, chunk_form);

    char chunk_status[768];
    snprintf(chunk_status, sizeof(chunk_status),
        "<div class='status-box'>"
        "<div class='status-title'>📊 Status dos Servomotores:</div>"
        "<div>Horizontal: <b>%d° [%s]</b></div>"
        "<div>Vertical: <b>%d° [%s]</b></div>"
        "<div style='margin-top: 8px;'>Status Wi-Fi: <span class='badge %s'>%s</span></div>"
        "</div>"
        "</div>"
        "</body>"
        "</html>",
        est.angulo_horizontal, ori_h,
        est.angulo_vertical, ori_v,
        wifi_esta_conectado() ? "badge-ok" : "badge-off",
        wifi_esta_conectado() ? "CONECTADO AO ROTEADOR" : "DESCONECTADO"
    );
    httpd_resp_sendstr_chunk(req, chunk_status);

    // Finaliza o envio de chunks
    httpd_resp_sendstr_chunk(req, NULL);
    return ESP_OK;
}

// Handler do envio do formulario (POST /salvar)
static esp_err_t salvar_post_handler(httpd_req_t *req) {
    char buf[256];
    int remaining = req->content_len;
    if (remaining <= 0 || remaining >= (int)sizeof(buf)) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    int ret = httpd_req_recv(req, buf, remaining);
    if (ret <= 0) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    buf[ret] = '\0';

    char ssid[33] = {0};
    char pass[65] = {0};

    get_form_param(buf, "ssid", ssid, sizeof(ssid));
    get_form_param(buf, "pass", pass, sizeof(pass));

    ESP_LOGI(TAG, "Recebido novo Wi-Fi pelo Portal Web: SSID='%s'", ssid);

    // Salva na memoria flash NVS e inicia a conexao
    wifi_conectar_nova_rede(ssid, pass);

    httpd_resp_set_type(req, "text/html; charset=utf-8");

    httpd_resp_sendstr_chunk(req,
        "<!DOCTYPE html>"
        "<html lang='pt-BR'>"
        "<head>"
        "<meta charset='UTF-8'>"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>"
        "<title>Conectando...</title>"
        "<style>"
        "* { box-sizing: border-box; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; }"
        "body { background: #f0f2f5; display: flex; justify-content: center; padding: 20px; text-align: center; margin: 0; }"
        ".card { background: #fff; border-radius: 16px; padding: 32px 24px; max-width: 400px; box-shadow: 0 4px 14px rgba(0,0,0,0.1); margin-top: 30px; }"
        "h2 { color: #137333; margin-top: 0; }"
        "p { color: #3c4043; line-height: 1.5; font-size: 15px; }"
        ".net { background: #e8f0fe; color: #1a73e8; padding: 6px 12px; border-radius: 6px; font-weight: bold; display: inline-block; margin: 8px 0; }"
        "</style>"
        "</head>"
        "<body>"
        "<div class='card'>"
        "<h2>✔ Credenciais Salvas!</h2>"
        "<p>O ESP32 está conectando na rede:<br>"
    );

    char chunk_net[128];
    snprintf(chunk_net, sizeof(chunk_net), "<span class='net'>%s</span></p>", ssid);
    httpd_resp_sendstr_chunk(req, chunk_net);

    httpd_resp_sendstr_chunk(req,
        "<p>Assim que conectado, a telemetria MQTT será enviada automaticamente.</p>"
        "<p style='color: #70757a; font-size: 13px;'>Você já pode fechar esta tela.</p>"
        "</div>"
        "</body>"
        "</html>"
    );

    httpd_resp_sendstr_chunk(req, NULL);
    return ESP_OK;
}

// Redirecionamento para o Portal Cativo (HTTP 302)
static esp_err_t captive_portal_redirect_handler(httpd_req_t *req) {
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    httpd_resp_send(req, "<html><head><meta http-equiv='refresh' content='0;url=http://192.168.4.1/'></head><body>Redirecionando...</body></html>", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// Redirecionamento em caso de 404 (qualquer pagina desconhecida digitada no navegador)
static esp_err_t http_404_error_handler(httpd_req_t *req, httpd_err_code_t err) {
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    httpd_resp_send(req, "<html><head><meta http-equiv='refresh' content='0;url=http://192.168.4.1/'></head><body>Redirecionando...</body></html>", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t webserver_iniciar(void) {
    if (s_server != NULL) {
        return ESP_OK;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_open_sockets = 7;
    config.lru_purge_enable = true;

    esp_err_t ret = httpd_start(&s_server, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao iniciar o servidor HTTP: %s", esp_err_to_name(ret));
        return ret;
    }

    // 1. Rota Principal GET /
    httpd_uri_t uri_root = {
        .uri      = "/",
        .method   = HTTP_GET,
        .handler  = root_get_handler
    };
    httpd_register_uri_handler(s_server, &uri_root);

    // 2. Rota de Salvamento POST /salvar
    httpd_uri_t uri_salvar = {
        .uri      = "/salvar",
        .method   = HTTP_POST,
        .handler  = salvar_post_handler
    };
    httpd_register_uri_handler(s_server, &uri_salvar);

    // 3. Rotas conhecidas de deteccao de Portal Cativo (Android, iOS, Windows)
    httpd_uri_t uri_c1 = { .uri = "/generate_204", .method = HTTP_GET, .handler = captive_portal_redirect_handler };
    httpd_uri_t uri_c2 = { .uri = "/gen_204", .method = HTTP_GET, .handler = captive_portal_redirect_handler };
    httpd_uri_t uri_c3 = { .uri = "/hotspot-detect.html", .method = HTTP_GET, .handler = captive_portal_redirect_handler };
    httpd_uri_t uri_c4 = { .uri = "/connecttest.txt", .method = HTTP_GET, .handler = captive_portal_redirect_handler };

    httpd_register_uri_handler(s_server, &uri_c1);
    httpd_register_uri_handler(s_server, &uri_c2);
    httpd_register_uri_handler(s_server, &uri_c3);
    httpd_register_uri_handler(s_server, &uri_c4);

    // Redireciona qualquer 404 para a raiz / (Captive Portal)
    httpd_register_err_handler(s_server, HTTPD_404_NOT_FOUND, http_404_error_handler);

    ESP_LOGI(TAG, "Servidor Web HTTP iniciado na porta 80 com Portal Cativo ativo.");
    return ESP_OK;
}

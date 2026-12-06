#include "controle.h"
#include "config_projeto.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <stdlib.h>

static const char *TAG = "controle";

static SemaphoreHandle_t mutex_estado = NULL;
static estado_sistema_t estado_global = {
    .angulo_horizontal = ANGULO_INICIAL_HORIZ,
    .angulo_vertical   = ANGULO_INICIAL_VERT,
    .delta_horizontal  = 0,
    .delta_vertical    = 0,
    .sistema_estavel   = true,
    .wifi_conectado    = false,
    .mqtt_conectado    = false
};

static void task_controle(void *arg) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    ldr_leituras_t raw;

    float f_sup = 0, f_inf = 0, f_esq = 0, f_dir = 0;
    bool primeira_amostra = true;

    int ang_h = ANGULO_INICIAL_HORIZ;
    int ang_v = ANGULO_INICIAL_VERT;

    ESP_LOGI(TAG, "Task de rastreamento local iniciada (Periodo=%d ms, Deadband=%d, Passo=%d deg)",
             PERIODO_CONTROLE_MS, LIMIAR_DEADBAND, PASSO_SERVO_GRAUS);

    while (1) {
        if (io_ler_ldrs(&raw)) {
            // 1. Filtragem digital por media movel exponencial (EMA) para eliminar ruido (RNF04, RNF05)
            if (primeira_amostra) {
                f_sup = (float)raw.superior;
                f_inf = (float)raw.inferior;
                f_esq = (float)raw.esquerda;
                f_dir = (float)raw.direita;
                primeira_amostra = false;
            } else {
                f_sup = FILTRO_EMA_ALPHA * (float)raw.superior + (1.0f - FILTRO_EMA_ALPHA) * f_sup;
                f_inf = FILTRO_EMA_ALPHA * (float)raw.inferior + (1.0f - FILTRO_EMA_ALPHA) * f_inf;
                f_esq = FILTRO_EMA_ALPHA * (float)raw.esquerda + (1.0f - FILTRO_EMA_ALPHA) * f_esq;
                f_dir = FILTRO_EMA_ALPHA * (float)raw.direita  + (1.0f - FILTRO_EMA_ALPHA) * f_dir;
            }

            int sup_val = (int)f_sup;
            int inf_val = (int)f_inf;
            int esq_val = (int)f_esq;
            int dir_val = (int)f_dir;

            // 2. Calculo dos deltas de luminosidade (RF02, RF03, RF04)
            int delta_h = dir_val - esq_val; // Positivo: mais luz a direita; Negativo: mais luz a esquerda
            int delta_v = sup_val - inf_val; // Positivo: mais luz em cima;    Negativo: mais luz em baixo

            // 3. Verificacao de nivel maximo (Corte Noturno)
            int max_luz = sup_val;
            if (inf_val > max_luz) max_luz = inf_val;
            if (esq_val > max_luz) max_luz = esq_val;
            if (dir_val > max_luz) max_luz = dir_val;

            bool estavel = true;

            // Apenas executa ajuste se houver nivel suficiente de iluminacao
            if (max_luz >= NIVEL_MINIMO_LUZ_ADC) {
                // --- Ajuste do Servo Horizontal (SM1: GPIO 18) ---
                if (abs(delta_h) > LIMIAR_DEADBAND) {
                    estavel = false;
                    int ang_h_ant = ang_h;
                    const char *sentido_h = "";
                    if (delta_h > 0) {
                        ang_h += PASSO_SERVO_GRAUS;
                        sentido_h = "DIREITA ➡";
                    } else {
                        ang_h -= PASSO_SERVO_GRAUS;
                        sentido_h = "ESQUERDA ⬅";
                    }

                    // Delimitacao mecanica segura (RNF03)
                    if (ang_h < ANGULO_MINIMO) ang_h = ANGULO_MINIMO;
                    if (ang_h > ANGULO_MAXIMO) ang_h = ANGULO_MAXIMO;

                    if (ang_h != ang_h_ant) {
                        io_servo_horizontal_angulo(ang_h);
                        const char *ori_h = (ang_h > 95) ? "DIREITA" : (ang_h < 85) ? "ESQUERDA" : "CENTRO";
                        ESP_LOGI(TAG, ">> [HORIZONTAL] Movendo p/ %s | Angulo: %d° (Orientacao: %s) | DeltaH: %d",
                                 sentido_h, ang_h, ori_h, delta_h);
                    }
                }

                // --- Ajuste do Servo Vertical (SM2: GPIO 19) ---
                if (abs(delta_v) > LIMIAR_DEADBAND) {
                    estavel = false;
                    int ang_v_ant = ang_v;
                    const char *sentido_v = "";
                    if (delta_v > 0) {
                        ang_v += PASSO_SERVO_GRAUS;
                        sentido_v = "CIMA ⬆";
                    } else {
                        ang_v -= PASSO_SERVO_GRAUS;
                        sentido_v = "BAIXO ⬇";
                    }

                    // Delimitacao mecanica segura (RNF03)
                    if (ang_v < ANGULO_MINIMO) ang_v = ANGULO_MINIMO;
                    if (ang_v > ANGULO_MAXIMO) ang_v = ANGULO_MAXIMO;

                    if (ang_v != ang_v_ant) {
                        io_servo_vertical_angulo(ang_v);
                        const char *ori_v = (ang_v > 95) ? "CIMA" : (ang_v < 85) ? "BAIXO" : "CENTRO";
                        ESP_LOGI(TAG, ">> [VERTICAL]   Movendo p/ %s | Angulo: %d° (Orientacao: %s) | DeltaV: %d",
                                 sentido_v, ang_v, ori_v, delta_v);
                    }
                }
            } else {
                // Notifica caso o corte noturno esteja bloqueando movimentos
                static int contador_noite = 0;
                if (++contador_noite % 20 == 0) {
                    ESP_LOGW(TAG, "Corte Noturno: Luz maxima (%d) abaixo do nivel minimo (%d)", max_luz, NIVEL_MINIMO_LUZ_ADC);
                }
            }

            // 4. Atualizacao thread-safe do estado compartilhado para fins de telemetria
            if (xSemaphoreTake(mutex_estado, pdMS_TO_TICKS(10)) == pdTRUE) {
                estado_global.angulo_horizontal = ang_h;
                estado_global.angulo_vertical   = ang_v;
                estado_global.delta_horizontal  = delta_h;
                estado_global.delta_vertical    = delta_v;
                estado_global.sistema_estavel   = estavel;
                estado_global.ldr_bruto         = raw;
                estado_global.ldr_filtrado      = (ldr_leituras_t){
                    .superior = sup_val,
                    .inferior = inf_val,
                    .esquerda = esq_val,
                    .direita  = dir_val,
                    .valido   = true
                };
                xSemaphoreGive(mutex_estado);
            }
        }

        // Aguarda deterministico para a proxima iteracao (RNF01)
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(PERIODO_CONTROLE_MS));
    }
}

void controle_init(void) {
    if (!mutex_estado) {
        mutex_estado = xSemaphoreCreateMutex();
    }

    // Criacao da task com prioridade 5 (alta prioridade, desacoplada da rede - RF12)
    xTaskCreate(task_controle, "task_controle", 4096, NULL, 5, NULL);
}

void controle_obter_estado(estado_sistema_t *dest) {
    if (!dest) return;
    if (mutex_estado && xSemaphoreTake(mutex_estado, pdMS_TO_TICKS(20)) == pdTRUE) {
        *dest = estado_global;
        xSemaphoreGive(mutex_estado);
    }
}

void controle_atualizar_status_rede(bool wifi, bool mqtt) {
    if (mutex_estado && xSemaphoreTake(mutex_estado, pdMS_TO_TICKS(10)) == pdTRUE) {
        estado_global.wifi_conectado = wifi;
        estado_global.mqtt_conectado = mqtt;
        xSemaphoreGive(mutex_estado);
    }
}

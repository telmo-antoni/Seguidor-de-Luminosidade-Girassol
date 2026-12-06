#include "io.h"
#include "config_projeto.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_adc/adc_oneshot.h"
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "io";

static adc_oneshot_unit_handle_t adc1_handle;

// Mapeamento dos canais do ADC1:
// GPIO 34 = ADC_CHANNEL_6 (LDR Superior)
// GPIO 35 = ADC_CHANNEL_7 (LDR Inferior)
// GPIO 32 = ADC_CHANNEL_4 (LDR Esquerda)
// GPIO 33 = ADC_CHANNEL_5 (LDR Direita)
static const adc_channel_t canais_adc[4] = {
    ADC_CHANNEL_6, // Superior (GPIO 34)
    ADC_CHANNEL_7, // Inferior (GPIO 35)
    ADC_CHANNEL_4, // Esquerda (GPIO 32)
    ADC_CHANNEL_5  // Direita  (GPIO 33)
};

static void configurar_pwm_servos(void) {
    // 1. Configurar Timer LEDC: 50 Hz (periodo de 20 ms), resolucao de 16 bits
    ledc_timer_config_t timer_cfg = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .duty_resolution  = LEDC_TIMER_16_BIT,
        .timer_num        = LEDC_TIMER_0,
        .freq_hz          = 50,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    // 2. Configurar Canal 0 para Servo Horizontal (SM1 - GPIO 18)
    ledc_channel_config_t ch_horiz = {
        .gpio_num         = GPIO_SERVO_HORIZONTAL,
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .channel          = LEDC_CHANNEL_0,
        .intr_type        = LEDC_INTR_DISABLE,
        .timer_sel        = LEDC_TIMER_0,
        .duty             = 0,
        .hpoint           = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_horiz));

    // 3. Configurar Canal 1 para Servo Vertical (SM2 - GPIO 19)
    ledc_channel_config_t ch_vert = {
        .gpio_num         = GPIO_SERVO_VERTICAL,
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .channel          = LEDC_CHANNEL_1,
        .intr_type        = LEDC_INTR_DISABLE,
        .timer_sel        = LEDC_TIMER_0,
        .duty             = 0,
        .hpoint           = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_vert));

    ESP_LOGI(TAG, "PWM LEDC configurado a 50Hz: Horizontal=GPIO%d, Vertical=GPIO%d",
             GPIO_SERVO_HORIZONTAL, GPIO_SERVO_VERTICAL);
}

static void configurar_adc_ldrs(void) {
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = ADC_UNIT_1
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &adc1_handle));

    // Atenuacao de 12dB permite medir ate ~3.3V com resolucao de 12 bits (0 a 4095)
    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12
    };

    for (int i = 0; i < 4; i++) {
        ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, canais_adc[i], &chan_cfg));
    }

    ESP_LOGI(TAG, "ADC1 configurado para 4 LDRs: Sup=GPIO%d, Inf=GPIO%d, Esq=GPIO%d, Dir=GPIO%d",
             GPIO_LDR_SUPERIOR, GPIO_LDR_INFERIOR, GPIO_LDR_ESQUERDA, GPIO_LDR_DIREITA);
}

void io_servo_teste_movimento(void) {
    ESP_LOGI(TAG, "==========================================================");
    ESP_LOGI(TAG, ">>> INICIANDO AUTO-TESTE MECANICO DOS SERVOMOTORES <<<");
    ESP_LOGI(TAG, "==========================================================");
    
    ESP_LOGI(TAG, "[AUTO-TESTE] Posicao 45°  -> Horiz:  45° [ESQUERDA] | Vert:  45° [BAIXO]");
    io_servo_horizontal_angulo(45);
    io_servo_vertical_angulo(45);
    vTaskDelay(pdMS_TO_TICKS(800));

    ESP_LOGI(TAG, "[AUTO-TESTE] Posicao 135° -> Horiz: 135° [DIREITA]  | Vert: 135° [CIMA]");
    io_servo_horizontal_angulo(135);
    io_servo_vertical_angulo(135);
    vTaskDelay(pdMS_TO_TICKS(800));

    ESP_LOGI(TAG, "[AUTO-TESTE] Posicao 90°  -> Horiz:  90° [CENTRO]   | Vert:  90° [CENTRO]");
    io_servo_horizontal_angulo(90);
    io_servo_vertical_angulo(90);
    vTaskDelay(pdMS_TO_TICKS(600));

    ESP_LOGI(TAG, ">>> AUTO-TESTE CONCLUIDO! Servos calibrados no CENTRO (90°) <<<");
}

void io_init(void) {
    configurar_adc_ldrs();
    configurar_pwm_servos();

    // Executa varredura de auto-teste na inicializacao para confirmar funcionamento fisico
    io_servo_teste_movimento();
}

bool io_ler_ldrs(ldr_leituras_t *leituras) {
    if (!leituras) return false;

    int leituras_acum[4] = {0};
    const int OVERSAMPLE = 8; // Suaviza o ruido do conversor ADC

    for (int canal = 0; canal < 4; canal++) {
        int soma = 0;
        int raw = 0;
        for (int i = 0; i < OVERSAMPLE; i++) {
            esp_err_t err = adc_oneshot_read(adc1_handle, canais_adc[canal], &raw);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Falha na leitura do ADC canal %d: %s", canais_adc[canal], esp_err_to_name(err));
                leituras->valido = false;
                return false;
            }
            soma += raw;
        }
        leituras_acum[canal] = soma / OVERSAMPLE;
    }

    leituras->superior = leituras_acum[0];
    leituras->inferior = leituras_acum[1];
    leituras->esquerda = leituras_acum[2];
    leituras->direita  = leituras_acum[3];
    leituras->valido   = true;

    return true;
}

static void set_servo_duty(ledc_channel_t channel, int angulo) {
    if (angulo < ANGULO_MINIMO) angulo = ANGULO_MINIMO;
    if (angulo > ANGULO_MAXIMO) angulo = ANGULO_MAXIMO;

    // Converte angulo (0 a 180) para pulso em microssegundos (500 a 2500 us)
    uint32_t pulso_us = SERVO_PULSO_MIN_US + (angulo * (SERVO_PULSO_MAX_US - SERVO_PULSO_MIN_US)) / 180;

    // Converte pulso_us para duty em timer de 16 bits (65536) com frequencia de 50 Hz (periodo de 20.000 us)
    uint32_t duty = (uint32_t)(((uint64_t)pulso_us * 65536ULL) / 20000ULL);

    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, channel, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, channel));
}

void io_servo_horizontal_angulo(int angulo) {
    set_servo_duty(LEDC_CHANNEL_0, angulo);
}

void io_servo_vertical_angulo(int angulo) {
    set_servo_duty(LEDC_CHANNEL_1, angulo);
}

#pragma once

#include "sdkconfig.h"

/* =========================================================================
 * PINAGEM DE HARDWARE (ESP32 DevKit V1)
 * ========================================================================= */

// Servomotores SG90 (Controle PWM 50 Hz via driver LEDC)
#define GPIO_SERVO_HORIZONTAL     18   // SM1: Movimento Esquerda / Direita
#define GPIO_SERVO_VERTICAL       19   // SM2: Movimento Cima / Baixo

// Sensores LDR (Conectados ao ADC1 - Divisores de tensao 10 kOhm para GND a 3.3V)
#define GPIO_LDR_SUPERIOR         34   // LDR1 (ADC1_CHANNEL_6)
#define GPIO_LDR_INFERIOR         35   // LDR2 (ADC1_CHANNEL_7)
#define GPIO_LDR_ESQUERDA         32   // LDR3 (ADC1_CHANNEL_4)
#define GPIO_LDR_DIREITA          33   // LDR4 (ADC1_CHANNEL_5)

/* =========================================================================
 * CALIBRACAO MECANICA E ELETRICA DOS SERVOS (RNF02, RNF03, RNF05, RNF07)
 * ========================================================================= */

#define ANGULO_INICIAL_HORIZ      90   // Angulo inicial de repouso horizontal (graus)
#define ANGULO_INICIAL_VERT       90   // Angulo inicial de repouso vertical (graus)

// Limites seguros de curso mecanico para evitar estol e danos as engrenagens (RNF03)
#define ANGULO_MINIMO             15   // Limite inferior (graus)
#define ANGULO_MAXIMO            165   // Limite superior (graus)

// Incremento angular por ciclo de controle (RNF05: movimento visivel e firme para vencer deadband)
#define PASSO_SERVO_GRAUS          6   // Graus por passo (ajustado para movimento mais nitido e agil)

// Calibracao dos pulsos PWM para SG90 padrao real (50 Hz = periodo de 20.000 us)
#define SERVO_PULSO_MIN_US       500   // Pulso real para 0 graus (500 us)
#define SERVO_PULSO_MAX_US      2400   // Pulso real para 180 graus (2400 us)

/* =========================================================================
 * PARAMETROS DO ALGORITMO DE CONTROLE E FILTRAGEM (RF08, RNF04, RNF05)
 * ========================================================================= */

// Banda morta no ADC (0 a 4095): reduzida de 180 para 80 para maior sensibilidade
#define LIMIAR_DEADBAND           80   // Diferenca minima de luminosidade para atuar

// Corte noturno: leitura minima no ADC para considerar luz ambiente valida
#define NIVEL_MINIMO_LUZ_ADC      80   // Leitura minima necessaria no ADC

// Coeficiente do filtro passa-baixa EMA (Exponential Moving Average)
#define FILTRO_EMA_ALPHA        0.25f  // Ponderacao da amostra recente (0.05 a 0.5)

// Periodo de execucao da malha de controle local
#define PERIODO_CONTROLE_MS      150   // 150 ms entre avaliacoes de posicao

// Periodo de publicacao das telemetrias MQTT
#define PERIODO_TELEMETRIA_MS   1000   // 1 segundo entre envios MQTT (RF11)

/* =========================================================================
 * DEFINICOES DE REDE WI-FI E BROKER MQTT (RF09, RF10, RF11, RF12)
 * ========================================================================= */

// Configuracao do Wi-Fi proprio gerado pelo ESP32 (Modo Access Point / SoftAP)
#define WIFI_AP_SSID             "ESP32-Seguidor-Solar" // Nome da rede emitida pelo ESP32
#define WIFI_AP_PASS             "configureme"             // Senha da rede do ESP32 (minimo 8 caracteres)
#define WIFI_AP_CANAL            1                      // Canal Wi-Fi (1 a 13)
#define WIFI_AP_MAX_CONN         4                      // Maximo de conexoes simultaneas

// Configuracao para conexao em roteador externo (Modo Station)
#ifdef CONFIG_WIFI_SSID
#define WIFI_SSID_PADRAO         CONFIG_WIFI_SSID
#else
#define WIFI_SSID_PADRAO         ""
#endif

#ifdef CONFIG_WIFI_PASSWORD
#define WIFI_PASS_PADRAO         CONFIG_WIFI_PASSWORD
#else
#define WIFI_PASS_PADRAO         ""
#endif

#ifdef CONFIG_MQTT_BROKER_URI
#define MQTT_BROKER_URI          CONFIG_MQTT_BROKER_URI
#else
#define MQTT_BROKER_URI          "mqtt://broker.hivemq.com:1883"
#endif

// Topicos MQTT oficiais exigidos pela especificacao
#define TOPICO_LDR_SUPERIOR      "/aula/ldr/superior"
#define TOPICO_LDR_INFERIOR      "/aula/ldr/inferior"
#define TOPICO_LDR_ESQUERDA      "/aula/ldr/esquerda"
#define TOPICO_LDR_DIREITA       "/aula/ldr/direita"
#define TOPICO_SERVO_HORIZ       "/aula/servo/horizontal"
#define TOPICO_SERVO_VERT        "/aula/servo/vertical"

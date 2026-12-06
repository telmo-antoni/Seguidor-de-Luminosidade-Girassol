#pragma once

#include <stdbool.h>
#include <stdint.h>

// Estrutura para leituras analógicas dos 4 LDRs
typedef struct {
    int superior;
    int inferior;
    int esquerda;
    int direita;
    bool valido;
} ldr_leituras_t;

/**
 * @brief Inicializa o conversor ADC1 para os 4 LDRs e o driver LEDC (PWM 50 Hz) para os 2 servomotores.
 */
void io_init(void);

/**
 * @brief Realiza a leitura e oversampling dos 4 sensores LDR.
 * @param[out] leituras Estrutura preenchida com as leituras analógicas (0 a 4095).
 * @return true se todas as leituras foram efetuadas com sucesso, false caso ocorra falha.
 */
bool io_ler_ldrs(ldr_leituras_t *leituras);

/**
 * @brief Executa um movimento de teste (varredura 45 -> 135 -> 90 graus) para validar o acionamento do TowerPro 9g.
 */
void io_servo_teste_movimento(void);

/**
 * @brief Atualiza a posicao angular do servo horizontal (SM1 - GPIO 18).
 * @param angulo Posicao desejada em graus (15 a 165).
 */
void io_servo_horizontal_angulo(int angulo);

/**
 * @brief Atualiza a posicao angular do servo vertical (SM2 - GPIO 19).
 * @param angulo Posicao desejada em graus (15 a 165).
 */
void io_servo_vertical_angulo(int angulo);

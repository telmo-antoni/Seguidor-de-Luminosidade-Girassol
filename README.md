# Seguidor de Luminosidade com ESP32 (4 LDRs + 2 Servos SG90)

Projeto desenvolvido para ESP32 DevKit V1 utilizando o framework oficial **ESP-IDF v6.1**, projetado com separação estrita de camadas e arquitetura multitarefa preemptiva (FreeRTOS).

---

## 1. Conexões de Hardware

### A. Sensores LDR (ADC1)
Cada LDR está configurado em um divisor de tensão com um resistor de $10\text{ k}\Omega$ conectado ao GND. O terminal superior de cada LDR é alimentado nos $3{,}3\text{V}$ do ESP32:

* **LDR1 (Superior)**: Conectado ao **GPIO 34** (Canal `ADC1_CHANNEL_6`).
* **LDR2 (Inferior)**: Conectado ao **GPIO 35** (Canal `ADC1_CHANNEL_7`).
* **LDR3 (Esquerda)**: Conectado ao **GPIO 32** (Canal `ADC1_CHANNEL_4`).
* **LDR4 (Direita)**: Conectado ao **GPIO 33** (Canal `ADC1_CHANNEL_5`).

> [!NOTE]
> Todos os 4 canais estão no **ADC1**, o que permite leitura analógica sequencial enquanto o rádio Wi-Fi está em operação.

### B. Servomotores SG90 (LEDC PWM 50 Hz)
* **Servo Horizontal (SM1 - Esquerda/Direita)**: Sinal no **GPIO 18** (Canal LEDC 0).
* **Servo Vertical (SM2 - Cima/Baixo)**: Sinal no **GPIO 19** (Canal LEDC 1).
* **Alimentação dos Servos**: Fonte externa de $+5\text{V}$ / $2\text{A}$ com o **GND obrigatoriamente interligado ao GND do ESP32**.

---

## 2. Tópicos MQTT Publicados

Broker: `broker.hivemq.com:1883`

| Tópico | Tipo / Faixa | Descrição |
| :--- | :---: | :--- |
| `/aula/ldr/superior` | `0` a `4095` | Leitura filtrada do LDR superior |
| `/aula/ldr/inferior` | `0` a `4095` | Leitura filtrada do LDR inferior |
| `/aula/ldr/esquerda` | `0` a `4095` | Leitura filtrada do LDR esquerdo |
| `/aula/ldr/direita` | `0` a `4095` | Leitura filtrada do LDR direito |
| `/aula/servo/horizontal` | `0` a `180` | Ângulo atual do servo horizontal |
| `/aula/servo/vertical` | `0` a `180` | Ângulo atual do servo vertical |

---

## 3. Matriz de Requisitos Atendidos

* **RF01 a RF04**: Leitura e identificação das diferenças luminosas nos eixos horizontal e vertical.
* **RF05 e RF06**: Controle por modulação de largura de pulso (PWM 50 Hz) para posicionamento dos servos.
* **RF07**: Laço de controle contínuo em FreeRTOS.
* **RF08 e RNF05**: Zona morta (`LIMIAR_DEADBAND = 80`) e filtro passa-baixa EMA ($\alpha = 0{,}25$) para eliminar oscilações indesejadas e ruído do ADC.
* **RF09 a RF11**: Conexão Wi-Fi Station e envio periódico de telemetrias ao HiveMQ.
* **RF12**: A tarefa de controle (`task_controle`) opera isolada com prioridade 5 e não faz bloqueios de rede. Quedas de Wi-Fi ou broker MQTT não afetam a movimentação dos servos.
* **RNF01 a RNF03**: Operação contínua automática, isolamento de fontes de tensão/corrente e limites seguros de ângulo ($15^\circ$ a $165^\circ$).
* **RNF06 e RNF07**: Código de cores, isolamento dos sensores e centralização de todos os parâmetros em `config_projeto.h`.

---

## 4. Instruções de Compilação e Gravação

1. Abra o terminal **ESP-IDF v6.1**.
2. Navegue até este diretório:
   ```bash
   cd Seguidor-de-Luminosidade-Girassol
   ```
3. (Opcional) Configure seu SSID e senha de Wi-Fi:
   ```bash
   idf.py menuconfig
   ```
   *Ou edite diretamente as macros `WIFI_SSID_PADRAO` e `WIFI_PASS_PADRAO` em `main/config_projeto.h`.*
4. Compile o projeto:
   ```bash
   idf.py build
   ```
5. Grave no ESP32 e abra o monitor serial (substitua `COMx` pela porta do seu ESP32):
   ```bash
   idf.py -p COM3 flash monitor
   ```

## Publicação

Configurações de rede originais omitidas. Configure Wi-Fi e broker em menuconfig. O arquivo sdkconfig e os diretórios de compilação não são versionados. A compilação desta cópia não foi verificada.

Antes de usar, altere a senha de exemplo do ponto de acesso em `main/config_projeto.h`. O broker público e os tópicos MQTT compartilhados servem para demonstração, não para dados privados.

## Download do projeto

[Baixar código-fonte completo (ZIP)](https://github.com/telmo-antoni/Seguidor-de-Luminosidade-Girassol/archive/refs/heads/main.zip)

[Esquemático elétrico reconstruído](Hardware/Esquematico.md)

![Esquemático](Hardware/Esquematico.svg)

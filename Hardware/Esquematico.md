# Hardware — esquemático de interligação

![Esquemático reconstruído](Esquematico.svg)

Desenho reconstruído a partir da pinagem e das conexões descritas em `main/config_projeto.h`, `main/io.c` e README; não é o esquemático original do protótipo e não foi validado em bancada.

| Função | GPIO ESP32 |
|---|---:|
| LDR superior | 34 |
| LDR inferior | 35 |
| LDR esquerdo | 32 |
| LDR direito | 33 |
| Servo horizontal | 18 |
| Servo vertical | 19 |

Cada LDR liga a 3,3 V e a uma resistência de 10 kΩ para GND, com o nó intermediário no ADC correspondente. Servos SG90: alimentação externa de 5 V / 2 A conforme README original, sinal PWM de 50 Hz, GND comum com o ESP32. Confirmar pinagem física, corrente real e níveis lógicos antes da montagem.

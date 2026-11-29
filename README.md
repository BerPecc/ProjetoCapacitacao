# ProjetoCapacitacao

Documentação da arquitetura, configuração, pinagem e funcionamento do firmware do robô em **ESP32-S3** com **PlatformIO**, ponte H **TB6612FNG**, dois servomotores **SG90** e controle via **Bluepad32**.

---

## 1. Visão Geral da Arquitetura

O projeto está organizado em camadas desacopladas:

1. **Configurações (`include/Configs/`)**: centraliza bibliotecas, mapeamento de pinos e parâmetros do controle/servos.
2. **Hardware (`include/Hardware/` e `src/Hardware/`)**: encapsula o acionamento físico dos motores DC (`Ponte_h`) e dos servomotores (`Servomotor`).
3. **Controle (`include/Controle/` e `src/Controle/`)**: gerencia a conexão Bluetooth via Bluepad32, traduz os botões/analógicos em um `ComandoRobo` e aplica proteção de segurança (*failsafe* e filtro de MAC).
4. **Orquestração (`src/main.cpp`)**: instancia os objetos em `setup()` e conecta a leitura do controle aos atuadores no `loop()`.

```mermaid
flowchart TD
    G["Controle Bluetooth (Bluepad32)"] --> C["Classe Controle (controle.cpp)"]
    CFG["Configs (configs.hpp)"] --> C
    CFG --> M1["Ponte_h (tb6612fng.cpp)"]
    CFG --> S1["Servomotor (sg90.cpp)"]
    C -->|"ComandoRobo (motores e servos)"| MAIN["main.cpp (loop)"]
    MAIN -->|"setPower(-255..255)"| M1
    MAIN -->|"attack(0..80)"| S1
    M1 -->|"IN1/IN2 + PWM (0..255)"| HW1["TB6612FNG + Motores DC"]
    S1 -->|"PWM 50 Hz (500..2400 us)"| HW2["2x SG90 Espelhados"]
```

---

## 2. Configuração do Ambiente — [platformio.ini](platformio.ini)

| Diretiva | Valor | Função |
| --- | --- | --- |
| `platform` | `espressif32@6.10.0` | Mantém o core Arduino-ESP32 na família v2.x, necessária para compatibilidade com `ledcSetup`/`ledcAttachPin` usados em [tb6612fng.cpp](src/Hardware/tb6612fng.cpp). |
| `board` | `esp32-s3-devkitc-1` | Define a placa alvo (ESP32-S3, 240 MHz, 8 MB Flash). |
| `framework` | `arduino` | Usa o framework Arduino. |
| `monitor_speed` | `115200` | Velocidade padrão do Monitor Serial, alinhada a `CONTROLE::BAUD_RATE`. |
| `platform_packages` | `framework-arduinoespressif32@https://github.com/maxgerhardt/pio-framework-bluepad32/...` | Substitui o core Arduino-ESP32 padrão pela versão modificada que já embute o **Bluepad32** (`<Bluepad32.h>`). |
| `lib_deps` | `madhephaestus/ESP32Servo` | Biblioteca usada pela classe `Servomotor` para gerar o sinal PWM de 50 Hz dos SG90. |

---

## 3. Pinagem e Configurações Centralizadas — [configs.hpp](include/Configs/configs.hpp)

O arquivo [configs.hpp](include/Configs/configs.hpp) é o cabeçalho base incluído por todas as classes do projeto. Ele carrega `<Arduino.h>`, `<Bluepad32.h>`, `<cstdint>` e `"ESP32Servo.h"` e define dois namespaces de configuração:

### 3.1 `namespace PINS`

Usa `enum class` com tipo base `std::uint8_t` para evitar conflitos de nomes e conversões implícitas acidentais:

| Grupo | Identificador | GPIO | Papel no Hardware |
| --- | --- | --- | --- |
| `PINS::PONTE_H` | `TB_PWMA` | `16` | PWM do canal A (motor esquerdo) |
| `PINS::PONTE_H` | `TB_AIN1` | `9` | Direção 1 do motor esquerdo |
| `PINS::PONTE_H` | `TB_AIN2` | `15` | Direção 2 do motor esquerdo |
| `PINS::PONTE_H` | `TB_STBY` | `13` | Standby da TB6612FNG (mantido em `HIGH` para habilitar a ponte) |
| `PINS::PONTE_H` | `TB_BIN1` | `3` | Direção 1 do motor direito |
| `PINS::PONTE_H` | `TB_BIN2` | `11` | Direção 2 do motor direito |
| `PINS::PONTE_H` | `TB_PWMB` | `10` | PWM do canal B (motor direito) |
| `PINS::SERVOMOTOR` | `SG90_ESQ` | `4` | Sinal do servo esquerdo |
| `PINS::SERVOMOTOR` | `SG90_DIR` | `5` | Sinal do servo direito |

### 3.2 `namespace CONTROLE`

| Constante | Valor | Descrição |
| --- | --- | --- |
| `BAUD_RATE` | `115200` | Taxa da comunicação Serial para logs de pareamento/MAC. |
| `USAR_FILTRO_MAC` | `false` | Quando `true`, aceita somente o controle cujo MAC bate com `MAC_AUTORIZADO`. |
| `MAC_AUTORIZADO[6]` | `{0x03, 0x22, ...}` | Endereço Bluetooth permitido quando o filtro está ativado. |
| `PWM_MAX` | `255` | Valor máximo de duty cycle (8 bits) aceito pelo PWM da TB6612FNG. |
| `VELOCIDADE_BOTOES` | `150` | Potência fixa aplicada ao dirigir pelos botões `A`/`B`/`X`/`Y`. |
| `DEADZONE_ANALOGICO` | `40` | Zona morta aplicada ao eixo X/Y do analógico esquerdo para ignorar folga no centro. |
| `ANALOGICO_MIN` / `ANALOGICO_MAX` | `-512` / `511` | Faixa normalizada dos eixos retornados pelo Bluepad32. |
| `SERVO_MIN` / `SERVO_MAX` | `0` / `80` | Limites físicos de segurança em graus aplicados dentro de `Servomotor::attack`. |
| `SERVO_ESQ_REPOUSO` / `SERVO_ESQ_ATIVADO` | `0` / `80` | Posições de repouso e levantamento do servo esquerdo (curso de 80°). |
| `SERVO_DIR_REPOUSO` / `SERVO_DIR_ATIVADO` | `80` / `0` | Posições espelhadas do servo direito para levantar a mesma peça junto com o esquerdo. |

---

## 4. Camada de Hardware

### 4.1 Ponte H TB6612FNG — [tb6612fng.hpp](include/Hardware/tb6612fng.hpp) e [tb6612fng.cpp](src/Hardware/tb6612fng.cpp)

A classe `Ponte_h` controla **um canal (um motor)** da TB6612FNG.

- **Atributos privados:** `pwm`, `in1`, `in2`, `stby` e `pwm_channel`.
- **Construtor `Ponte_h(pin_pwm, pin_in1, pin_in2, pwm_channel)`:**
  - Armazena os pinos recebidos em `this->...` e obtém `this->stby` a partir de `PINS::PONTE_H::TB_STBY`.
  - Configura todos os pinos como `OUTPUT` e coloca `TB_STBY` em `HIGH` para tirar a ponte H do modo standby.
  - Inicializa o periférico LEDC do ESP32 com `ledcSetup(this->pwm_channel, 10000, 8)` (frequência de **10 kHz** e resolução de **8 bits**, ou seja, `0` a `255`) e associa o canal ao pino PWM com `ledcAttachPin`.
- **Método `parar()`:**
  - Coloca `IN1 = LOW`, `IN2 = LOW` (roda livre / *stop*) e zera o duty cycle (`ledcWrite(..., 0)`).
- **Método `setPower(int pwm)`:**
  - Aplica `constrain(pwm, -255, 255)`.
  - Se `pwm > 0`: define sentido direto (`IN1 = HIGH`, `IN2 = LOW`) e escreve `pwm` (`1..255`).
  - Se `pwm < 0`: define sentido reverso (`IN1 = LOW`, `IN2 = HIGH`), converte para positivo com `pwm = abs(pwm)` (`1..255`) e escreve no PWM.
  - Se `pwm == 0`: chama `this->parar()`.

> [!NOTE]
> O sinal negativo em `setPower(int pwm)` é apenas uma convenção de software para escolher o sentido de rotação; o pino `PWMA`/`PWMB` da TB6612FNG recebe sempre valores positivos entre `0` e `255`.

### 4.2 Servomotor SG90 — [sg90.hpp](include/Hardware/sg90.hpp) e [sg90.cpp](src/Hardware/sg90.cpp)

A classe `Servomotor` controla um microservo SG90 via biblioteca `ESP32Servo`.

- **Atributos privados:** `pin` e o objeto `Servo servo`.
- **Construtor `Servomotor(uint8_t pin)`:**
  - Configura a frequência padrão de servos (`50 Hz`) e faz `attach(this->pin, 500, 2400)` definindo a largura de pulso entre `500 µs` e `2400 µs`.
- **Método `attack(int angle)`:**
  - Limita o ângulo com `constrain(angle, CONTROLE::SERVO_MIN, CONTROLE::SERVO_MAX)` (**0° a 80°**) para proteger a mecânica contra quebra e envia o comando com `this->servo.write(angle)`.

> [!WARNING]
> Em [sg90.cpp](src/Hardware/sg90.cpp), `pinMode(this->pin, OUTPUT)` é chamado **depois** de `this->servo.attach(...)`. Em alguns cores ESP32 isso pode sobrescrever o roteamento do canal LEDC no pino. Se os servos não responderem no teste em bancada, remova a linha `pinMode(this->pin, OUTPUT);` (o próprio `servo.attach` já configura o pino como saída).

---

## 5. Camada de Controle (Bluepad32) — [controle.hpp](include/Controle/controle.hpp) e [controle.cpp](src/Controle/controle.cpp)

### 5.1 Estrutura `ComandoRobo`

Serve como contrato de dados entre `Controle` e `main.cpp`, já inicializada na posição segura:
- `motorEsquerdo = 0` e `motorDireito = 0` (motores parados);
- `servoEsquerdo = CONTROLE::SERVO_ESQ_REPOUSO` (`0°`) e `servoDireito = CONTROLE::SERVO_DIR_REPOUSO` (`80°`).

### 5.2 Arquitetura da classe `Controle`

Como `BP32.setup(...)` exige ponteiros para funções estilo C (não aceita métodos de instância diretamente), a classe combina:
- **Ponteiro `static Controle* instancia`** e dois trampolins estáticos (`onConnectedCallback` e `onDisconnectedCallback`), que apenas redirecionam a chamada para a instância ativa;
- **Métodos e atributos de instância** (`this->meuControle`, `this->controleInvalido`, `this->usarFiltroMac`), mantendo o mesmo padrão orientado a objetos de `Ponte_h` e `Servomotor`.

### 5.3 Fluxo de conexão, filtro de MAC e desconexão segura

1. **`iniciar()`:**
   - Inicializa a Serial em `CONTROLE::BAUD_RATE`, registra os callbacks com `BP32.setup(...)` e limpa pareamentos anteriores com `BP32.forgetBluetoothKeys()`.
2. **`onConnected(ControllerPtr ctl)`:**
   - Lê `ctl->getProperties()` e imprime o endereço MAC no Monitor Serial (`%02X:...`).
   - Chama `this->ehAutorizado(properties)`. Se o filtro estiver ativo e o MAC não bater, guarda o ponteiro em `this->controleInvalido` (sem chamar `disconnect()` dentro do callback) e retorna.
   - Caso autorizado, armazena em `this->meuControle`.
3. **`onDisconnected(ControllerPtr ctl)`:**
   - Só limpa `this->meuControle = nullptr` se `this->meuControle == ctl`, evitando que a desconexão de um controle intruso derrube o controle autorizado.

### 5.4 Leitura de comandos e mapeamento — `lerComando(ComandoRobo& comando)`

Executado a cada ciclo do `loop()`:

1. **Atualização Bluetooth:** chama `BP32.update()`.
2. **Expulsão de controle não autorizado:** se `this->controleInvalido != nullptr`, chama `disconnect()` fora do callback e limpa o ponteiro.
3. **Failsafe:** reinicia `comando = ComandoRobo{}` (motores `0`, servos em repouso). Se não houver controle conectado, retorna `true` imediatamente para garantir que o robô pare.
4. **Tração (prioridade para botões, depois analógico):**
   - `Y`: frente (`+VELOCIDADE_BOTOES`, `+VELOCIDADE_BOTOES`);
   - `A`: ré (`-VELOCIDADE_BOTOES`, `-VELOCIDADE_BOTOES`);
   - `B`: curva à direita (`+VELOCIDADE_BOTOES`, `0`);
   - `X`: curva à esquerda (`0`, `+VELOCIDADE_BOTOES`);
   - **Nenhum botão pressionado (arcade drive proporcional):**
     - Lê `-axisY()` (invertido porque cima é negativo no Bluepad32) e `axisX()`, aplica `aplicarDeadzone(...)`, mapeia de `-512..511` para `-255..255` e calcula:
       - `motorEsquerdo = constrain(frentePwm + giroPwm, -255, 255)`
       - `motorDireito = constrain(frentePwm - giroPwm, -255, 255)`
5. **Acionamento sincronizado dos dois servos:**
   - Se `R1` **ou** `L1` estiver pressionado: move os dois servos juntos de forma espelhada (`SERVO_ESQ_ATIVADO = 80°`, `SERVO_DIR_ATIVADO = 0°`).
   - Ao soltar: retorna ambos para repouso (`SERVO_ESQ_REPOUSO = 0°`, `SERVO_DIR_REPOUSO = 80°`).

---

## 6. Fluxo Principal — [main.cpp](src/main.cpp)

- **Globais:** ponteiros para `controle`, `motorEsquerdo`, `motorDireito`, `servoEsquerdo` e `servoDireito`.
- **`setup()`:**
  - Instancia os dois motores nos canais PWM `0` (esquerdo) e `1` (direito), os dois servos e o controle usando os pinos de `PINS` convertidos via `static_cast<uint8_t>`.
  - Garante o estado inicial seguro (`parar()` nos motores e posição de repouso nos dois servos) e chama `controle->iniciar()`.
- **`loop()`:**
  - Cria `ComandoRobo comando`, chama `controle->lerComando(comando)` e aplica os valores nos motores (`setPower`) e nos dois servos (`attack`).

---

## 7. Checklist de Bancada e Pontos de Atenção

> [!IMPORTANT]
> **Compatibilidade ESP32-S3 × KAP-G7:** o ESP32-S3 possui apenas **BLE** (sem Bluetooth Classic). Teste os modos de pareamento do seu KAP-G7 acompanhando o Monitor Serial (`115200`). Caso o seu lote do KAP-G7 opere apenas em Bluetooth Classic, será necessário usar um ESP32 clássico ou um controle BLE.

1. **Configurar o filtro de MAC:** pareie o controle com `USAR_FILTRO_MAC = false`, anote o MAC impresso no Monitor Serial, copie os 6 bytes para `CONTROLE::MAC_AUTORIZADO` em [configs.hpp](include/Configs/configs.hpp) e troque `USAR_FILTRO_MAC` para `true`.
2. **Alinhar os dois SG90 antes de montar a peça:** ligue o robô sem o braço preso para os servos irem a `0°` (esquerdo) e `80°` (direito), depois parafuse os horns alinhados na posição abaixada.
3. **Ajustar folga do analógico:** se o robô se mover sozinho com o stick solto, aumente `CONTROLE::DEADZONE_ANALOGICO` em [configs.hpp](include/Configs/configs.hpp).

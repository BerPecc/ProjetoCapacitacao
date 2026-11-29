#include "../include/Configs/configs.hpp"

/*
 * ============================================================================
 * TESTE DE CONEXAO: ESP32-S3 + CONTROLE KAPBOM KAP-G7 (BLUEPAD32)
 * ============================================================================
 * Este arquivo testa APENAS o Bluetooth e a leitura dos botoes/analogicos do
 * controle (nao aciona motores nem servos).
 *
 * COMO RODAR NO PLATFORMIO:
 *   - Selecione o ambiente "teste-kap-g7" e clique em Upload + Monitor Serial
 *   - Ou via terminal: pio run -e teste-kap-g7 -t upload -t monitor
 *
 * COMO TESTAR O KAP-G7:
 *   1. Abra o Monitor Serial em 115200 baud.
 *   2. Coloque o KAP-G7 em modo de pareamento (tente os modos disponiveis no
 *      seu lote, como: HOME+X, HOME+A, HOME+Y ou HOME+R1 / modo iOS-Xbox).
 *   3. Observe se o MAC e os botoes aparecem no Serial.
 *
 * ============================================================================
 * MEDIDAS A SEREM TOMADAS CASO O RESULTADO NAO SEJA O ESPERADO:
 * ============================================================================
 *
 * [CASO 1] Nada aparece no Monitor Serial (tela em branco):
 *   - Verifique se a velocidade do Monitor Serial esta em 115200 baud.
 *   - Verifique se o cabo USB eh de dados (e nao apenas carregamento).
 *   - Se estiver usando a porta USB nativa do ESP32-S3 (em vez da porta UART),
 *     adicione no platformio.ini (no ambiente usado):
 *       build_flags = -DARDUINO_USB_CDC_ON_BOOT=1
 *
 * [CASO 2] Aparece "Aguardando pareamento BLE...", mas o KAP-G7 NUNCA conecta
 *          em nenhum modo de pareamento (HOME+X, HOME+A, HOME+Y, HOME+R1):
 *   - Causa provavel: o seu lote do KAP-G7 opera apenas em Bluetooth Classic
 *     (BR/EDR). O ESP32-S3 possui SOMENTE BLE 5.0 no hardware e nao pode ser
 *     forcado por software a aceitar Bluetooth Classic.
 *   - Medidas possiveis:
 *     (A) Trocar a placa por um ESP32 classico (ex.: ESP32-WROOM-32 DevKit v1):
 *         1. No platformio.ini, alterar "board = esp32-s3-devkitc-1" para
 *            "board = esp32dev".
 *         2. Em include/Configs/configs.hpp, trocar os pinos 9, 10 e 11
 *            (TB_AIN1, TB_PWMB, TB_BIN2), pois no ESP32 classico esses pinos
 *            sao ligados a memoria flash interna e travam a placa.
 *     (B) Trocar o controle por um modelo com suporte a BLE (ex.: controle
 *         Xbox Wireless com firmware v5+ ou gamepad BLE).
 *     (C) Manter o ESP32-S3 e substituir o Bluepad32 por controle via app BLE
 *         no celular ou via Wi-Fi / ESP-NOW.
 *
 * [CASO 3] O KAP-G7 conecta, mas os botoes A/B/X/Y ou o eixo Y estao invertidos:
 *   - Alguns modos do KAP-G7 trocam A<->B, X<->Y ou invertem o sinal do eixo Y.
 *   - Medida: anote aqui no Serial qual botao/sinal muda quando voce aperta
 *     cada tecla fisica e ajuste os ifs em src/Controle/controle.cpp
 *     (ex.: remover o sinal "-" de "-this->meuControle->axisY()" ou trocar
 *     a()/b()/x()/y()).
 *
 * [CASO 4] O KAP-G7 conecta, mas axisX ou axisY nao ficam em 0 com o analogico
 *          solto (drift / folga no centro):
 *   - Medida: observe o maior valor absoluto mostrado em repouso no Serial e
 *     aumente CONTROLE::DEADZONE_ANALOGICO em include/Configs/configs.hpp
 *     (ex.: de 40 para 60, 80 ou 100) para um valor acima desse ruido.
 *
 * [CASO 5] O KAP-G7 conecta, mas L1/R1 nao mudam no Serial (servos nao iriam
 *          levantar):
 *   - Medida: aperte os gatilhos/ombros e olhe os campos "L1 R1 L2 R2",
 *     "brake", "throttle" e "btnMask (0x....)". Depois atualize a condicao dos
 *     servos em src/Controle/controle.cpp para o botao que realmente respondeu.
 *
 * [CASO 6] O KAP-G7 conecta normalmente e voce quer travar o robo so nesse
 *          controle (evitar interferencia de outros controles na sala):
 *   - Medida: copie o trecho "{0x.., 0x.., ...}" impresso no momento da
 *     conexao para CONTROLE::MAC_AUTORIZADO em include/Configs/configs.hpp e
 *     altere CONTROLE::USAR_FILTRO_MAC para true.
 * ============================================================================
 */

ControllerPtr controleTeste = nullptr;
unsigned long ultimoPrintEspera = 0;
unsigned long ultimoPrintDados = 0;

void onConnectedTeste(ControllerPtr ctl) {
    ControllerProperties props = ctl->getProperties();
    controleTeste = ctl;

    Serial.println("\n========================================");
    Serial.println("SUCESSO: CONTROLE CONECTADO AO ESP32-S3!");
    Serial.printf("Modelo: %s\n", ctl->getModelName().c_str());
    Serial.printf("Gamepad: %s | VID: 0x%04X | PID: 0x%04X\n",
                  ctl->isGamepad() ? "SIM" : "NAO",
                  props.vendor_id,
                  props.product_id);
    Serial.printf("MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  props.btaddr[0], props.btaddr[1], props.btaddr[2],
                  props.btaddr[3], props.btaddr[4], props.btaddr[5]);
    Serial.printf("Formato para configs.hpp -> MAC_AUTORIZADO[6] = "
                  "{0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X};\n",
                  props.btaddr[0], props.btaddr[1], props.btaddr[2],
                  props.btaddr[3], props.btaddr[4], props.btaddr[5]);
    Serial.println("Teste agora A, B, X, Y, L1, R1, L2, R2 e o analogico.");
    Serial.println("========================================\n");
}

void onDisconnectedTeste(ControllerPtr ctl) {
    if (controleTeste == ctl) {
        controleTeste = nullptr;
        Serial.println("\n--> Controle desconectado. Voltando a aguardar pareamento...\n");
    }
}

void setup() {
    Serial.begin(CONTROLE::BAUD_RATE);
    delay(1500);

    Serial.println("\n========================================");
    Serial.println("TESTE BLUEPAD32 - ESP32-S3 + KAP-G7");
    Serial.printf("Firmware Bluepad32: %s\n", BP32.firmwareVersion());

    const uint8_t* addr = BP32.localBdAddress();
    Serial.printf("MAC do ESP32-S3: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);

    BP32.setup(&onConnectedTeste, &onDisconnectedTeste);
    BP32.forgetBluetoothKeys();

    Serial.println("Lembrete: ESP32-S3 aceita apenas BLE.");
    Serial.println("Coloque o KAP-G7 em pareamento e aguarde...");
    Serial.println("========================================\n");
}

void loop() {
    BP32.update();

    unsigned long agora = millis();

    if (controleTeste == nullptr || !controleTeste->isConnected()) {
        if (agora - ultimoPrintEspera >= 3000) {
            ultimoPrintEspera = agora;
            Serial.println("Aguardando pareamento BLE... (nenhum controle conectado)");
        }
        return;
    }

    if (controleTeste->hasData() && (agora - ultimoPrintDados >= 150)) {
        ultimoPrintDados = agora;
        Serial.printf(
            "A:%d B:%d X:%d Y:%d | L1:%d R1:%d L2:%d R2:%d | "
            "dpad:0x%02X btnMask:0x%04X | "
            "L(%4d,%4d) R(%4d,%4d) | brake:%4d throttle:%4d\n",
            controleTeste->a(),
            controleTeste->b(),
            controleTeste->x(),
            controleTeste->y(),
            controleTeste->l1(),
            controleTeste->r1(),
            controleTeste->l2(),
            controleTeste->r2(),
            controleTeste->dpad(),
            controleTeste->buttons(),
            controleTeste->axisX(),
            controleTeste->axisY(),
            controleTeste->axisRX(),
            controleTeste->axisRY(),
            controleTeste->brake(),
            controleTeste->throttle());
    }
}

#include "../include/Configs/configs.hpp"
#include "../include/Controle/controle.hpp"
#include "../include/Hardware/sg90.hpp"
#include "../include/Hardware/tb6612fng.hpp"

Controle* controle = nullptr;
Ponte_h* motorEsquerdo = nullptr;
Ponte_h* motorDireito = nullptr;
Servomotor* servoEsquerdo = nullptr;
Servomotor* servoDireito = nullptr;

void setup() {
    motorEsquerdo = new Ponte_h(static_cast<uint8_t>(PINS::PONTE_H::TB_PWMA),
                                static_cast<uint8_t>(PINS::PONTE_H::TB_AIN1),
                                static_cast<uint8_t>(PINS::PONTE_H::TB_AIN2), 0);
    motorDireito = new Ponte_h(static_cast<uint8_t>(PINS::PONTE_H::TB_PWMB),
                               static_cast<uint8_t>(PINS::PONTE_H::TB_BIN1),
                               static_cast<uint8_t>(PINS::PONTE_H::TB_BIN2), 1);
    servoEsquerdo = new Servomotor(static_cast<uint8_t>(PINS::SERVOMOTOR::SG90_ESQ));
    servoDireito = new Servomotor(static_cast<uint8_t>(PINS::SERVOMOTOR::SG90_DIR));
    controle = new Controle();

    motorEsquerdo->parar();
    motorDireito->parar();
    servoEsquerdo->attack(CONTROLE::SERVO_ESQ_REPOUSO);
    servoDireito->attack(CONTROLE::SERVO_DIR_REPOUSO);
    controle->iniciar();
}

void loop() {
    ComandoRobo comando;
    if (controle->lerComando(comando)) {
        motorEsquerdo->setPower(comando.motorEsquerdo);
        motorDireito->setPower(comando.motorDireito);
        servoEsquerdo->attack(comando.servoEsquerdo);
        servoDireito->attack(comando.servoDireito);
    }
}

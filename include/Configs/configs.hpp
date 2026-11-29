#pragma once

#include <Arduino.h>
#include <Bluepad32.h>
#include <cstdint>
#include "ESP32Servo.h"

namespace PINS{
    enum class PONTE_H : std::uint8_t {
        TB_PWMA = 16,
        TB_AIN2 = 15,
        TB_AIN1 = 9,
        TB_STBY = 13,
        TB_BIN1 = 3,
        TB_BIN2 = 11,
        TB_PWMB = 10
    };

    enum class SERVOMOTOR : std::uint8_t {
        SG90_ESQ = 4,
        SG90_DIR = 5
    };
}

namespace CONTROLE{
    constexpr unsigned long BAUD_RATE = 115200;
    constexpr bool USAR_FILTRO_MAC = false;
    constexpr std::uint8_t MAC_AUTORIZADO[6] = {0x03, 0x22, 0x20, 0x13, 0x5F, 0xEA};

    // TB6612FNG usa PWM de 0 a 255 (o sinal negativo em Ponte_h::setPower indica ré)
    constexpr int PWM_MAX = 255;
    constexpr int VELOCIDADE_BOTOES = 150;
    constexpr int DEADZONE_ANALOGICO = 40;
    constexpr int ANALOGICO_MIN = -512;
    constexpr int ANALOGICO_MAX = 511;

    // Curso máximo de 80 graus com os dois servos levantando juntos de forma espelhada
    constexpr int SERVO_MIN = 0;
    constexpr int SERVO_MAX = 80;
    constexpr int SERVO_ESQ_REPOUSO = 0;
    constexpr int SERVO_ESQ_ATIVADO = 80;
    constexpr int SERVO_DIR_REPOUSO = 80;
    constexpr int SERVO_DIR_ATIVADO = 0;
}

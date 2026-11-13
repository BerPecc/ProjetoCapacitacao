#pragma once

#include "./Hardware/sg90.hpp"

Servomotor::Servomotor(uint8_t pin){
    this->pin = pin;
    this->servo.setPeriodHertz(50); //freq do servomotor padrão
    this->servo.attach(this->pin, 500, 2400); //conecta o pino ao PWM do servo
    pinMode(this->pin, OUTPUT);
}

void Servomotor::attack(int angle){
    angle = constrain(angle, 0, 80); //limitado a 0 e 80 graus  
    this->servo.write(angle); //move o servo instantaneamente
}


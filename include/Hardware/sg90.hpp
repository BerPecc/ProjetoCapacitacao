#pragma once

#include "../Configs/configs.hpp"
class Servomotor{
    private:
        uint8_t pin;
        Servo servo;
    public:
        Servomotor(uint8_t pin);
        void attack(int angle);
    };
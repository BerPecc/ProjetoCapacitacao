#pragma once

#include "../Configs/configs.hpp"

struct ComandoRobo{
    int motorEsquerdo = 0;
    int motorDireito = 0;
    int servoEsquerdo = CONTROLE::SERVO_ESQ_REPOUSO;
    int servoDireito = CONTROLE::SERVO_DIR_REPOUSO;
};

class Controle{
    private:
        ControllerPtr meuControle = nullptr;
        ControllerPtr controleInvalido = nullptr;
        bool usarFiltroMac;

        static Controle* instancia;
        static void onConnectedCallback(ControllerPtr ctl);
        static void onDisconnectedCallback(ControllerPtr ctl);

        void onConnected(ControllerPtr ctl);
        void onDisconnected(ControllerPtr ctl);
        bool ehAutorizado(const ControllerProperties& properties);
        int aplicarDeadzone(int valor);
    public:
        Controle(bool usarFiltroMac = CONTROLE::USAR_FILTRO_MAC);
        void iniciar();
        bool lerComando(ComandoRobo& comando);
};

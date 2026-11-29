#include "./Controle/controle.hpp"

Controle* Controle::instancia = nullptr;

Controle::Controle(bool usarFiltroMac){
    this->meuControle = nullptr;
    this->controleInvalido = nullptr;
    this->usarFiltroMac = usarFiltroMac;
    Controle::instancia = this;
}

void Controle::onConnectedCallback(ControllerPtr ctl){
    if(Controle::instancia != nullptr){
        Controle::instancia->onConnected(ctl);
    }
}

void Controle::onDisconnectedCallback(ControllerPtr ctl){
    if(Controle::instancia != nullptr){
        Controle::instancia->onDisconnected(ctl);
    }
}

bool Controle::ehAutorizado(const ControllerProperties& properties){
    if(!this->usarFiltroMac){
        return true;
    }

    for(int i = 0; i < 6; i++){
        if(properties.btaddr[i] != CONTROLE::MAC_AUTORIZADO[i]){
            return false;
        }
    }
    return true;
}

int Controle::aplicarDeadzone(int valor){
    return (abs(valor) < CONTROLE::DEADZONE_ANALOGICO) ? 0 : valor;
}

void Controle::onConnected(ControllerPtr ctl){
    ControllerProperties properties = ctl->getProperties();

    Serial.printf("Controle detectado - MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  properties.btaddr[0], properties.btaddr[1], properties.btaddr[2],
                  properties.btaddr[3], properties.btaddr[4], properties.btaddr[5]);

    if(!this->ehAutorizado(properties)){
        Serial.println("Controle nao autorizado detectado! Agendando desconexao...");
        this->controleInvalido = ctl;
        return;
    }

    this->meuControle = ctl;
    Serial.println("--> CONTROLE AUTORIZADO CONECTADO! <--");
}

void Controle::onDisconnected(ControllerPtr ctl){
    if(this->meuControle == ctl){
        this->meuControle = nullptr;
        Serial.println("--> Controle AUTORIZADO desconectado. <--");
    }else{
        Serial.println("--> Controle nao autorizado desconectado. <--");
    }
}

void Controle::iniciar(){
    Controle::instancia = this;
    Serial.begin(CONTROLE::BAUD_RATE);
    BP32.setup(&Controle::onConnectedCallback, &Controle::onDisconnectedCallback);
    BP32.forgetBluetoothKeys();
    Serial.println("Bluepad32 iniciado. Aguardando pareamento do controle...");
}

bool Controle::lerComando(ComandoRobo& comando){
    BP32.update();

    if(this->controleInvalido != nullptr){
        if(this->controleInvalido->isConnected()){
            this->controleInvalido->disconnect();
            Serial.println("Desconectando controle nao autorizado...");
        }
        this->controleInvalido = nullptr;
    }

    comando = ComandoRobo{};

    if(this->meuControle == nullptr || !this->meuControle->isConnected()){
        return true;
    }

    if(this->meuControle->y()){
        comando.motorEsquerdo = CONTROLE::VELOCIDADE_BOTOES;
        comando.motorDireito = CONTROLE::VELOCIDADE_BOTOES;
    }else if(this->meuControle->a()){
        comando.motorEsquerdo = -CONTROLE::VELOCIDADE_BOTOES;
        comando.motorDireito = -CONTROLE::VELOCIDADE_BOTOES;
    }else if(this->meuControle->b()){
        comando.motorEsquerdo = CONTROLE::VELOCIDADE_BOTOES;
        comando.motorDireito = 0;
    }else if(this->meuControle->x()){
        comando.motorEsquerdo = 0;
        comando.motorDireito = CONTROLE::VELOCIDADE_BOTOES;
    }else{
        int frente = this->aplicarDeadzone(-this->meuControle->axisY());
        int giro = this->aplicarDeadzone(this->meuControle->axisX());

        int frentePwm = map(frente, CONTROLE::ANALOGICO_MIN, CONTROLE::ANALOGICO_MAX, -CONTROLE::PWM_MAX, CONTROLE::PWM_MAX);
        int giroPwm = map(giro, CONTROLE::ANALOGICO_MIN, CONTROLE::ANALOGICO_MAX, -CONTROLE::PWM_MAX, CONTROLE::PWM_MAX);

        comando.motorEsquerdo = constrain(frentePwm + giroPwm, -CONTROLE::PWM_MAX, CONTROLE::PWM_MAX);
        comando.motorDireito = constrain(frentePwm - giroPwm, -CONTROLE::PWM_MAX, CONTROLE::PWM_MAX);
    }

    // Os dois servos levantam juntos (espelhados) dentro do curso de 80 graus
    if(this->meuControle->r1() || this->meuControle->l1()){
        comando.servoEsquerdo = CONTROLE::SERVO_ESQ_ATIVADO;
        comando.servoDireito = CONTROLE::SERVO_DIR_ATIVADO;
    }else{
        comando.servoEsquerdo = CONTROLE::SERVO_ESQ_REPOUSO;
        comando.servoDireito = CONTROLE::SERVO_DIR_REPOUSO;
    }

    return true;
}

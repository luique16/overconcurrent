// cozinheiro.cpp - THREAD do cozinheiro
//
// Para fazer um prato o cozinheiro precisa, NESTA ORDEM, de:
//   1) 1 unidade de alimento base   (semaforo "alimento")
//   2) 1 pedido da fila             (semaforo "pedidos")
//   3) 1 vaga livre no balcao       (semaforo "vagas_balcao")
//   4) 1 fogao livre                (semaforo "fogoes")
// Todos os cozinheiros pegam os recursos sempre nessa mesma ordem, e quem
// segura um recurso so espera por outro que alguem de FORA do grupo libera
// (cliente, garcom, comprador) ou que um cozinheiro ja pronto devolve.
// Por isso nao existe deadlock.
#include <string>

#include "estado.h"
#include "funcionarios.h"

using namespace std;

void cozinheiro(int id) {
    Status& meu_status = status_cozinheiro[id];
    bool tenho_alimento = false;

    while (aberto) {
        // 1) Pega 1 alimento base do estoque (dorme se o estoque estiver vazio)
        if (!tenho_alimento) {
            mudar_status(meu_status, "esperando alimento base", false, Etapa::ESPERA_ALIMENTO);
            if (!esperar(alimento)) break;          // [SEMAFORO 2] acquire
            { Trava t; qtd_alimento--; }
            tenho_alimento = true;
        }

        // 2) Espera um pedido chegar (dorme se a fila estiver vazia)
        mudar_status(meu_status, "esperando pedido", false, Etapa::ESPERA_PEDIDO);
        if (!esperar(pedidos)) break;               // [SEMAFORO 1] acquire
        Pedido pedido{};
        {
            Trava t;
            pedido = fila_pedidos.front();
            fila_pedidos.pop();
            meu_status.pedido = pedido.id;
        }

        // 3) Reserva um lugar no balcao para o prato (dorme se o balcao estiver cheio)
        mudar_status(meu_status, "esperando vaga no balcão", false, Etapa::ESPERA_BALCAO);
        if (!esperar(vagas_balcao)) break;          // [SEMAFORO 4] acquire

        // 4) Pega um fogao (dorme se todos estiverem ocupados)
        mudar_status(meu_status, "esperando fogão livre", false, Etapa::ESPERA_FOGAO);
        if (!esperar(fogoes)) break;                // [SEMAFORO 3] acquire
        { Trava t; fogoes_ocupados++; }

        // Cozinha!
        mudar_status(meu_status, "cozinhando pedido #" + to_string(pedido.id), true, Etapa::COZINHANDO);
        dormir(sortear(COZINHAR_MIN_MS, COZINHAR_MAX_MS));

        { Trava t; fogoes_ocupados--; }
        fogoes.release();                           // [SEMAFORO 3] devolve o fogao

        // Coloca o prato no balcao e avisa os garcons
        { Trava t; balcao.push(pedido.id); meu_status.pedido = 0; }
        pratos_prontos.release();                   // [SEMAFORO 5] release
        tenho_alimento = false;                     // o alimento foi gasto no prato
        registrar("Cozinheiro " + to_string(id + 1) + " terminou o pedido #" + to_string(pedido.id));
    }
}

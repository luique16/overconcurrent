// garcom.cpp - THREAD do garcom (consumidor dos pratos prontos)
#include <string>

#include "estado.h"
#include "funcionarios.h"

using namespace std;

void garcom(int id) {
    Status& meu_status = status_garcom[id];

    while (aberto) {
        // Espera aparecer um prato no balcao (dorme se o balcao estiver vazio)
        mudar_status(meu_status, "esperando prato pronto", false, Etapa::ESPERA_PRATO);
        if (!esperar(pratos_prontos)) break;        // [SEMAFORO 5] acquire

        // Pega o prato e libera o lugar no balcao para os cozinheiros
        int pedido;
        {
            Trava t;
            pedido = balcao.front();
            balcao.pop();
            meu_status.pedido = pedido;
        }
        vagas_balcao.release();                     // [SEMAFORO 4] release

        // Leva o prato ate o cliente
        mudar_status(meu_status, "levando prato ao cliente", true, Etapa::ENTREGANDO);
        dormir(sortear(ENTREGAR_MIN_MS, ENTREGAR_MAX_MS));

        // Recebe o pagamento
        {
            Trava t;
            dinheiro += PRECO_PRATO;
            entregues++;
            meu_status.pedido = 0;
        }
        registrar("Garçom " + to_string(id + 1) + " entregou o pedido #" + to_string(pedido) +
                  "  +R$ " + to_string(PRECO_PRATO));
    }
}

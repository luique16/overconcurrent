// comprador.cpp - THREAD do comprador (so existe depois de contratado)
// Vigia o estoque e, quando esta acabando, vai ao mercado repor.
// E o mesmo que o jogador faz na tecla 5, so que automatico.
#include "estado.h"
#include "funcionarios.h"

using namespace std;

void comprador() {
    while (aberto) {
        mudar_status(status_comprador, "vigiando o estoque", false, Etapa::VIGIANDO);
        dormir(500);

        bool precisa;
        {
            Trava t;
            precisa = qtd_alimento <= LIMITE_ESTOQUE_COMPRADOR && dinheiro >= CUSTO_LOTE;
        }
        if (!precisa) continue;

        mudar_status(status_comprador, "indo ao mercado", true, Etapa::NO_MERCADO);
        dormir(COMPRADOR_VIAGEM_MS);
        if (comprar_lote())                          // [SEMAFORO 2] release (dentro de comprar_lote)
            registrar("Comprador trouxe +" + to_string(TAM_LOTE) + " de alimento base");
    }
}

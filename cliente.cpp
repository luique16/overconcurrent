// cliente.cpp - THREAD do salao: gera pedidos (produtor) e perde clientes impacientes
#include <algorithm>
#include <chrono>
#include <string>

#include "estado.h"
#include "funcionarios.h"

using namespace std;
using namespace std::chrono;

// Quanto tempo ate o proximo cliente chegar. Fica mais rapido a cada prato entregue.
static int proximo_intervalo() {
    int ja_entregues;
    { Trava t; ja_entregues = entregues; }
    int base = max(CHEGADA_MIN_MS, CHEGADA_INICIAL_MS - CHEGADA_RAMPA_MS * ja_entregues);
    return base * sortear(80, 120) / 100;
}

// Tira da fila os pedidos cuja paciencia acabou.
static void descartar_vencidos() {
    while (true) {
        int id;
        {
            Trava t;
            if (fila_pedidos.empty()) return;
            auto espera = duration_cast<milliseconds>(steady_clock::now() - fila_pedidos.front().chegada);
            if (espera.count() < PACIENCIA_MS) return;

            // Cada pedido na fila corresponde a 1 permissao no semaforo "pedidos".
            // Ao remover um pedido sem cozinhar, tambem consumimos essa permissao.
            // Se nao conseguir, um cozinheiro esta pegando o pedido agora: deixa pra la.
            if (!pedidos.try_acquire()) return;

            id = fila_pedidos.front().id;
            fila_pedidos.pop();
            perdidos++;
        }
        registrar("Cliente #" + to_string(id) + " cansou de esperar e foi embora!");
    }
}

void cliente() {
    while (aberto) {
        // Espera o proximo cliente chegar (conferindo os pedidos vencidos enquanto isso)
        for (int resto = proximo_intervalo(); resto > 0 && aberto; resto -= 100) {
            dormir(100);
            descartar_vencidos();
        }
        if (!aberto) break;

        int id;
        {
            Trava t;
            id = proximo_pedido++;
            fila_pedidos.push({id, steady_clock::now()});
        }
        pedidos.release();      // [SEMAFORO 1] avisa: tem pedido novo para algum cozinheiro
        registrar("Cliente #" + to_string(id) + " chegou e fez um pedido");
    }
}

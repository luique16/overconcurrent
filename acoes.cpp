// acoes.cpp - Compras e contratacoes do jogador (executam na thread principal)
#include "acoes.h"

#include <cctype>
#include <string>

#include "estado.h"
#include "funcionarios.h"

using namespace std;

static void contratar_cozinheiro(vector<thread>& threads) {
    int id, custo;
    {
        Trava t;
        if (n_cozinheiros >= MAX_FUNC) return;
        custo = custo_cozinheiro(n_cozinheiros);
        if (dinheiro < custo) return;
        dinheiro -= custo;
        id = n_cozinheiros++;
    }
    threads.emplace_back(cozinheiro, id);       // nasce uma THREAD nova
    registrar("Contratou o Cozinheiro " + to_string(id + 1) + "  -R$ " + to_string(custo));
}

static void contratar_garcom(vector<thread>& threads) {
    int id, custo;
    {
        Trava t;
        if (n_garcons >= MAX_FUNC) return;
        custo = custo_garcom(n_garcons);
        if (dinheiro < custo) return;
        dinheiro -= custo;
        id = n_garcons++;
    }
    threads.emplace_back(garcom, id);           // nasce uma THREAD nova
    registrar("Contratou o Garçom " + to_string(id + 1) + "  -R$ " + to_string(custo));
}

static void comprar_fogao() {
    int custo;
    {
        Trava t;
        if (n_fogoes >= MAX_FOGOES) return;
        custo = custo_fogao(n_fogoes);
        if (dinheiro < custo) return;
        dinheiro -= custo;
        n_fogoes++;
    }
    fogoes.release();                           // [SEMAFORO 3] +1 fogao: mais uma permissao
    registrar("Instalou um fogão novo  -R$ " + to_string(custo));
}

static void contratar_comprador(vector<thread>& threads) {
    {
        Trava t;
        if (tem_comprador || dinheiro < CUSTO_COMPRADOR) return;
        dinheiro -= CUSTO_COMPRADOR;
        tem_comprador = true;
    }
    threads.emplace_back(comprador);            // nasce uma THREAD nova
    registrar("Contratou o Comprador  -R$ " + to_string(CUSTO_COMPRADOR));
}

void processar_tecla(int tecla, vector<thread>& threads) {
    switch (tecla) {
        case '1': contratar_cozinheiro(threads); break;
        case '2': contratar_garcom(threads); break;
        case '3': comprar_fogao(); break;
        case '4': contratar_comprador(threads); break;
        case '5':
            if (comprar_lote())
                registrar("Comprou +" + to_string(TAM_LOTE) + " de alimento base  -R$ " + to_string(CUSTO_LOTE));
            break;
        default: break;
    }
}

// estado.cpp - Definicao dos semaforos, do estado compartilhado e das funcoes auxiliares
#include "estado.h"

#include <algorithm>
#include <deque>
#include <random>
#include <thread>

using namespace std;

// ---------------- Semaforos ----------------
counting_semaphore<> pedidos(0);
counting_semaphore<> alimento(ALIMENTO_INICIAL);
counting_semaphore<> fogoes(FOGOES_INICIAL);
counting_semaphore<> vagas_balcao(CAPACIDADE_BALCAO);
counting_semaphore<> pratos_prontos(0);
binary_semaphore mutex_estado(1);

// ---------------- Estado compartilhado ----------------
atomic<bool> aberto(true);

int dinheiro = DINHEIRO_INICIAL;
int entregues = 0;
int perdidos = 0;
int qtd_alimento = ALIMENTO_INICIAL;
int fogoes_ocupados = 0;
int n_cozinheiros = 1;
int n_garcons = 1;
int n_fogoes = FOGOES_INICIAL;
bool tem_comprador = false;
int proximo_pedido = 1;

queue<Pedido> fila_pedidos;
queue<int> balcao;
Status status_cozinheiro[MAX_FUNC];
Status status_garcom[MAX_FUNC];
Status status_comprador;

static deque<string> eventos;   // protegido por mutex_estado

// ---------------- Funcoes auxiliares ----------------
bool esperar(counting_semaphore<>& s) {
    while (aberto) {
        if (s.try_acquire_for(chrono::milliseconds(200))) return true;
    }
    return false;
}

void dormir(int ms) {
    while (ms > 0 && aberto) {
        int passo = min(ms, 100);
        this_thread::sleep_for(chrono::milliseconds(passo));
        ms -= passo;
    }
}

int sortear(int minimo, int maximo) {
    thread_local mt19937 gerador(random_device{}());
    return uniform_int_distribution<int>(minimo, maximo)(gerador);
}

void registrar(const string& mensagem) {
    Trava t;
    eventos.push_back(mensagem);
    if (eventos.size() > 20) eventos.pop_front();
}

void mudar_status(Status& alvo, const string& texto, bool trabalhando, Etapa etapa) {
    Trava t;
    alvo.texto = texto;
    alvo.trabalhando = trabalhando;
    alvo.etapa = etapa;
}

bool comprar_lote() {
    {
        Trava t;
        if (dinheiro < CUSTO_LOTE) return false;
        dinheiro -= CUSTO_LOTE;
        qtd_alimento += TAM_LOTE;
    }
    alimento.release(TAM_LOTE);     // repoe o estoque: acorda cozinheiros que esperavam alimento
    return true;
}

Foto tirar_foto() {
    Trava t;
    Foto f;
    f.dinheiro = dinheiro;
    f.entregues = entregues;
    f.perdidos = perdidos;
    f.qtd_fila = (int)fila_pedidos.size();
    f.qtd_alimento = qtd_alimento;
    f.qtd_balcao = (int)balcao.size();
    f.fogoes_ocupados = fogoes_ocupados;
    f.n_cozinheiros = n_cozinheiros;
    f.n_garcons = n_garcons;
    f.n_fogoes = n_fogoes;
    f.tem_comprador = tem_comprador;
    for (int i = 0; i < MAX_FUNC; i++) {
        f.status_cozinheiro[i] = status_cozinheiro[i];
        f.status_garcom[i] = status_garcom[i];
    }
    f.status_comprador = status_comprador;
    size_t inicio = eventos.size() > 4 ? eventos.size() - 4 : 0;
    for (size_t i = inicio; i < eventos.size(); i++) f.eventos.push_back(eventos[i]);

    // queue nao deixa percorrer: copia e vai tirando da copia
    auto agora = chrono::steady_clock::now();
    for (queue<Pedido> copia = fila_pedidos; !copia.empty(); copia.pop()) {
        auto espera = chrono::duration_cast<chrono::milliseconds>(agora - copia.front().chegada);
        f.fila.push_back({copia.front().id, (int)espera.count()});
    }
    return f;
}

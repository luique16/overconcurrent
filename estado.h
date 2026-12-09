// estado.h - SEMAFOROS e estado compartilhado entre TODAS as threads
#pragma once

#include <atomic>
#include <chrono>
#include <queue>
#include <semaphore>
#include <string>
#include <vector>

#include "config.h"

// ============================================================
//  SEMAFOROS  (os pontos de contato entre as threads)
// ============================================================

// [SEMAFORO 1] pedidos (contagem, comeca em 0)
//   Produtor-consumidor: o CLIENTE faz release a cada pedido novo,
//   o COZINHEIRO faz acquire e dorme enquanto nao houver pedido.
extern std::counting_semaphore<> pedidos;

// [SEMAFORO 2] alimento (contagem, comeca em ALIMENTO_INICIAL)
//   Estoque de alimento base. COZINHEIRO faz acquire (gasta 1 por prato);
//   COMPRADOR e o jogador (tecla 5) fazem release (repoem o estoque).
extern std::counting_semaphore<> alimento;

// [SEMAFORO 3] fogoes (contagem, comeca em FOGOES_INICIAL)
//   Recurso limitado: so cozinha quem conseguir um fogao livre.
//   Comprar um fogao novo = fogoes.release().
extern std::counting_semaphore<> fogoes;

// [SEMAFORO 4] vagas_balcao (contagem, comeca em CAPACIDADE_BALCAO)
//   Produtor-consumidor com buffer limitado (parte 1 de 2):
//   conta os lugares LIVRES no balcao. COZINHEIRO reserva uma vaga antes de
//   cozinhar; GARCOM devolve a vaga quando pega o prato.
extern std::counting_semaphore<> vagas_balcao;

// [SEMAFORO 5] pratos_prontos (contagem, comeca em 0)
//   Produtor-consumidor com buffer limitado (parte 2 de 2):
//   conta os pratos que ja estao no balcao. COZINHEIRO faz release,
//   GARCOM faz acquire e dorme enquanto nao houver prato.
extern std::counting_semaphore<> pratos_prontos;

// [SEMAFORO 6] mutex_estado (binario, comeca em 1)
//   Exclusao mutua: protege dinheiro, contadores, filas, status e log.
extern std::binary_semaphore mutex_estado;

// Atalho para usar o mutex_estado: a trava fecha no construtor (acquire)
// e abre sozinha no fim do bloco { } (release). Uso:  { Trava t; dinheiro++; }
// ATENCAO: nao da para travar duas vezes seguidas (o semaforo binario nao e recursivo).
struct Trava {
    Trava() { mutex_estado.acquire(); }
    ~Trava() { mutex_estado.release(); }
    Trava(const Trava&) = delete;
    Trava& operator=(const Trava&) = delete;
};

// ============================================================
//  ESTADO COMPARTILHADO  (so mexa com a Trava ativa)
// ============================================================

struct Pedido {
    int id;
    std::chrono::steady_clock::time_point chegada;
};

// Em que ponto do trabalho cada funcionario esta (a interface grafica usa
// isso para saber onde desenhar o boneco: na fila do fogao, na despensa...)
enum class Etapa {
    PARADO,
    ESPERA_ALIMENTO, ESPERA_PEDIDO, ESPERA_BALCAO, ESPERA_FOGAO, COZINHANDO,   // cozinheiro
    ESPERA_PRATO, ENTREGANDO,                                                  // garcom
    VIGIANDO, NO_MERCADO                                                       // comprador
};

// O que cada funcionario esta fazendo (a tela mostra isso)
struct Status {
    std::string texto;
    bool trabalhando = false;
    Etapa etapa = Etapa::PARADO;
    int pedido = 0;                 // pedido que o funcionario tem em maos (0 = nenhum)
};

extern std::atomic<bool> aberto;    // false = fim de jogo; todas as threads encerram

extern int dinheiro, entregues, perdidos;
extern int qtd_alimento;            // copia do estoque, so para mostrar na tela
extern int fogoes_ocupados;
extern int n_cozinheiros, n_garcons, n_fogoes;
extern bool tem_comprador;
extern int proximo_pedido;

extern std::queue<Pedido> fila_pedidos;
extern std::queue<int> balcao;      // pratos prontos no balcao (numero do pedido de cada um)
extern Status status_cozinheiro[MAX_FUNC];
extern Status status_garcom[MAX_FUNC];
extern Status status_comprador;

// ============================================================
//  FUNCOES AUXILIARES
// ============================================================

// Espera um semaforo, mas desiste se o jogo acabar (aberto == false).
// Retorna true se conseguiu pegar o semaforo.
bool esperar(std::counting_semaphore<>& s);

// Dorme ms milissegundos, acordando antes se o jogo acabar.
void dormir(int ms);

// Numero aleatorio em [minimo, maximo] (cada thread tem seu proprio gerador).
int sortear(int minimo, int maximo);

// Cada uma abaixo faz a propria Trava: NAO chame com a Trava ja ativa.
void registrar(const std::string& mensagem);                       // escreve no painel de eventos
void mudar_status(Status& alvo, const std::string& texto, bool trabalhando, Etapa etapa);
bool comprar_lote();                                               // gasta dinheiro e repoe o estoque

// Um cliente na fila, do jeito que a tela precisa ver
struct ClienteFila {
    int id;
    int espera_ms;                  // ha quanto tempo esta esperando
};

// Copia do estado para a tela desenhar sem segurar o mutex.
struct Foto {
    int dinheiro = 0, entregues = 0, perdidos = 0;
    int qtd_fila = 0, qtd_alimento = 0, qtd_balcao = 0;
    int fogoes_ocupados = 0, n_cozinheiros = 0, n_garcons = 0, n_fogoes = 0;
    bool tem_comprador = false;
    Status status_cozinheiro[MAX_FUNC];
    Status status_garcom[MAX_FUNC];
    Status status_comprador;
    std::vector<std::string> eventos;   // ultimos eventos (o mais novo por ultimo)
    std::vector<ClienteFila> fila;      // clientes na fila (o primeiro e o mais antigo)
};
Foto tirar_foto();

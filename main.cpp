// ============================================================
//  OVERCONCURRENT  -  SSC0140 Sistemas Operacionais I
//
//  Jogo de cozinha em que os funcionarios sao THREADS e os recursos
//  compartilhados (pedidos, alimento, fogoes, balcao) sao protegidos
//  por SEMAFOROS.
//
//  Arquivos:
//    config.h        regras e balanceamento
//    estado.*        SEMAFOROS + estado compartilhado
//    cliente.cpp     thread do salao (gera pedidos)
//    cozinheiro.cpp  thread do cozinheiro
//    garcom.cpp      thread do garcom
//    comprador.cpp   thread do comprador
//    acoes.*         teclas do jogador (contratar / comprar)
//    tela.*          interface   |   terminal.*  teclado e cores
//
//  Compilar:  make        Jogar:  ./overconcurrent
// ============================================================

#include <thread>
#include <vector>

#include "acoes.h"
#include "estado.h"
#include "funcionarios.h"
#include "tela.h"
#include "terminal.h"

using namespace std;

int main() {
    iniciar_terminal();
    if (!tela_titulo()) {
        restaurar_terminal();
        return 0;
    }

    // THREADS iniciais: o salao (clientes), 1 cozinheiro e 1 garcom.
    // A thread principal (esta) cuida da tela e do teclado.
    vector<thread> threads;
    threads.emplace_back(cliente);
    threads.emplace_back(cozinheiro, 0);
    threads.emplace_back(garcom, 0);

    bool venceu = false, desistiu = false;
    while (true) {
        Foto f = tirar_foto();
        desenhar(f);

        if (f.entregues >= META_PRATOS) { venceu = true; break; }
        if (f.perdidos >= MAX_PERDIDOS) break;

        int tecla = ler_tecla(100);        // espera ate 100 ms por uma tecla
        if (tecla == 'q' || tecla == 'Q') { desistiu = true; break; }
        processar_tecla(tecla, threads);
    }

    // Fim de jogo: avisa todas as threads e espera cada uma terminar
    aberto = false;
    for (auto& t : threads) t.join();

    if (!desistiu) tela_final(venceu, tirar_foto());
    restaurar_terminal();
    return 0;
}

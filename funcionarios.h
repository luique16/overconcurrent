// funcionarios.h - As THREADS do jogo (cada uma fica em seu proprio .cpp)
#pragma once

void cliente();             // 1 thread : gera pedidos e perde clientes impacientes
void cozinheiro(int id);    // 1 a 3    : transforma alimento base em prato
void garcom(int id);        // 1 a 3    : leva os pratos do balcao ao cliente
void comprador();           // 0 ou 1   : repoe o estoque sozinho

// acoes.h - O que acontece quando o jogador aperta uma tecla
#pragma once

#include <thread>
#include <vector>

// Contratar gente cria uma thread nova, por isso recebe o vetor de threads.
void processar_tecla(int tecla, std::vector<std::thread>& threads);

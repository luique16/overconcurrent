// tela.h - Desenho da interface do jogo (so a thread principal desenha)
#pragma once

#include "estado.h"

bool tela_titulo();                               // false se o jogador quiser sair
void desenhar(const Foto& f);                     // desenha um quadro do jogo
void tela_final(bool venceu, const Foto& f);      // vitoria ou game over

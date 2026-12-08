// terminal.h - Controle do terminal (POSIX: Linux, macOS, WSL) e cores ANSI.
// Nao usa nenhuma biblioteca externa: so termios/poll do proprio sistema.
#pragma once

#include <string>

// Cores e estilos (sequencias de escape ANSI)
inline const std::string RESET    = "\033[0m";
inline const std::string BOLD     = "\033[1m";
inline const std::string VERMELHO = "\033[31m";
inline const std::string VERDE    = "\033[32m";
inline const std::string AMARELO  = "\033[33m";
inline const std::string CIANO    = "\033[36m";
inline const std::string CINZA    = "\033[90m";

void iniciar_terminal();      // tecla sem Enter, sem eco, tela alternativa, cursor escondido
void restaurar_terminal();    // desfaz tudo (tambem e chamada sozinha ao sair ou no Ctrl+C)
int  ler_tecla(int espera_ms);            // devolve a tecla, ou -1 se nada foi apertado
void tamanho_terminal(int& linhas, int& colunas);
void escrever_tela(const std::string& texto);   // escreve tudo de uma vez (sem piscar)

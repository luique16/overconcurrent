// terminal.cpp - Controle do terminal (termios + poll)
#include "terminal.h"

#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static termios config_original;
static bool modo_jogo = false;

void restaurar_terminal() {
    if (!modo_jogo) return;
    modo_jogo = false;
    tcsetattr(STDIN_FILENO, TCSANOW, &config_original);
    // mostra o cursor e sai da tela alternativa
    const char* fim = "\033[0m\033[?25h\033[?1049l";
    ssize_t ignorado = write(STDOUT_FILENO, fim, strlen(fim));
    (void)ignorado;
}

static void ao_receber_sinal(int) {
    restaurar_terminal();
    _exit(130);
}

void iniciar_terminal() {
    if (tcgetattr(STDIN_FILENO, &config_original) != 0) return;   // nao e um terminal
    termios nova = config_original;
    nova.c_lflag &= ~(ICANON | ECHO);      // le tecla por tecla, sem mostrar o que digita
    tcsetattr(STDIN_FILENO, TCSANOW, &nova);
    modo_jogo = true;

    std::signal(SIGINT, ao_receber_sinal);     // Ctrl+C
    std::signal(SIGTERM, ao_receber_sinal);
    std::atexit(restaurar_terminal);

    fputs("\033[?1049h\033[?25l", stdout);     // tela alternativa + esconde cursor
    fflush(stdout);
}

int ler_tecla(int espera_ms) {
    pollfd p{STDIN_FILENO, POLLIN, 0};
    if (poll(&p, 1, espera_ms) <= 0) return -1;

    char c;
    ssize_t lidos = read(STDIN_FILENO, &c, 1);
    if (lidos == 0) return 'q';                // entrada fechada: encerra
    if (lidos < 0) return -1;

    if (c == 0x1B) {                           // setas e teclas especiais mandam varios bytes
        while (poll(&p, 1, 0) > 0 && read(STDIN_FILENO, &c, 1) == 1) {}
        return -1;
    }
    return c;
}

void tamanho_terminal(int& linhas, int& colunas) {
    winsize w{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_row > 0) {
        linhas = w.ws_row;
        colunas = w.ws_col;
    } else {
        linhas = 24;
        colunas = 80;
    }
}

void escrever_tela(const std::string& texto) {
    fwrite(texto.data(), 1, texto.size(), stdout);
    fflush(stdout);
}

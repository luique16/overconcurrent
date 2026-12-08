// tela.cpp - Desenho da interface (moldura, barras, cores)
#include "tela.h"

#include <algorithm>
#include <string>

#include "config.h"
#include "terminal.h"

using namespace std;

static const int LARG = 64;     // largura util dentro da moldura

// ---------------- Ferramentas de texto ----------------

// Tamanho do texto NA TELA: ignora codigos de cor e conta cada caractere UTF-8 uma vez.
static int largura_visivel(const string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = s[i];
        if (c == 0x1B) {
            while (i < s.size() && s[i] != 'm') i++;
        } else if ((c & 0xC0) != 0x80) {
            n++;
        }
    }
    return n;
}

static string esq(const string& s, int w) { return s + string(max(0, w - largura_visivel(s)), ' '); }
static string dir(const string& s, int w) { return string(max(0, w - largura_visivel(s)), ' ') + s; }

static string repetir(const string& s, int n) {
    string r;
    for (int i = 0; i < n; i++) r += s;
    return r;
}

static string barra(int valor, int maximo, int tamanho, const string& cor) {
    int cheio = maximo > 0 ? min(tamanho, valor * tamanho / maximo) : 0;
    if (valor > 0 && cheio == 0) cheio = 1;
    return cor + repetir("█", cheio) + CINZA + repetir("░", tamanho - cheio) + RESET;
}

// ---------------- Moldura ----------------

static string moldura_topo()   { return CIANO + "╔" + repetir("═", LARG + 2) + "╗" + RESET + "\033[K\n"; }
static string moldura_base()   { return CIANO + "╚" + repetir("═", LARG + 2) + "╝" + RESET + "\033[K\n"; }

static string linha(const string& conteudo) {
    return CIANO + "║" + RESET + " " + esq(conteudo, LARG) + " " + CIANO + "║" + RESET + "\033[K\n";
}

static string separador(const string& titulo) {
    string t = " " + titulo + " ";
    int resto = LARG + 2 - 2 - largura_visivel(t);
    return CIANO + "╠══" + BOLD + t + RESET + CIANO + repetir("═", resto) + "╣" + RESET + "\033[K\n";
}

// ---------------- Pedacos da tela ----------------

static string linha_func(const string& nome, bool contratado, const Status& s) {
    string r = esq(nome, 14);
    if (!contratado) return r + CINZA + "· vaga livre" + RESET;
    return r + (s.trabalhando ? VERDE + "● " : AMARELO + "○ ") + s.texto + RESET;
}

// Uma opcao do menu: "[1] Contratar cozinheiro   R$ 40"  (31 colunas)
static string comando(char tecla, const string& nome, const string& preco, bool ativo) {
    string txt = "[" + string(1, tecla) + "] " + nome;
    return (ativo ? VERDE : CINZA) + esq(txt, 24) + " " + dir(preco, 6) + RESET;
}

static string preco_texto(bool no_maximo, int custo) {
    return no_maximo ? string("MÁX") : "R$ " + to_string(custo);
}

// ---------------- Tela do jogo ----------------

void desenhar(const Foto& f) {
    string t = "\033[H";    // volta o cursor para o canto da tela
    t += moldura_topo();

    // Cabecalho: meta e vidas
    t += linha(BOLD + AMARELO + "OVERCONCURRENT" + RESET + "     Meta " +
               barra(f.entregues, META_PRATOS, 20, VERDE) + " " +
               dir(to_string(f.entregues), 2) + "/" + to_string(META_PRATOS) + " pratos");
    string vidas;
    for (int i = 0; i < MAX_PERDIDOS; i++) vidas += (i < f.perdidos ? VERMELHO + "● " : CINZA + "○ ");
    t += linha("Dinheiro " + VERDE + BOLD + "R$ " + dir(to_string(f.dinheiro), 4) + RESET +
               "        Clientes perdidos " + vidas + RESET +
               to_string(f.perdidos) + "/" + to_string(MAX_PERDIDOS));

    // Cozinha
    t += separador("COZINHA");
    t += linha(esq("Pedidos na fila", 18) +
               barra(f.qtd_fila, 10, 12, f.qtd_fila >= 6 ? VERMELHO : AMARELO) + " " + to_string(f.qtd_fila));
    t += linha(esq("Alimento base", 18) +
               barra(f.qtd_alimento, 20, 12, f.qtd_alimento <= 2 ? VERMELHO : VERDE) + " " + to_string(f.qtd_alimento));
    string fog;
    for (int i = 0; i < MAX_FOGOES; i++) {
        if (i < f.n_fogoes) fog += (i < f.fogoes_ocupados ? VERMELHO + "■ " : VERDE + "□ ");
        else fog += CINZA + "· ";
    }
    t += linha(esq("Fogões", 18) + fog + RESET + "(" + to_string(f.fogoes_ocupados) + "/" +
               to_string(f.n_fogoes) + " em uso)");
    t += linha(esq("Balcão de pratos", 18) +
               barra(f.qtd_balcao, CAPACIDADE_BALCAO, 12, AMARELO) + " " +
               to_string(f.qtd_balcao) + "/" + to_string(CAPACIDADE_BALCAO));

    // Equipe
    t += separador("EQUIPE");
    for (int i = 0; i < MAX_FUNC; i++)
        t += linha(linha_func("Cozinheiro " + to_string(i + 1), i < f.n_cozinheiros, f.status_cozinheiro[i]));
    for (int i = 0; i < MAX_FUNC; i++)
        t += linha(linha_func("Garçom " + to_string(i + 1), i < f.n_garcons, f.status_garcom[i]));
    t += linha(linha_func("Comprador", f.tem_comprador, f.status_comprador));

    // Menu
    t += separador("CONTRATAR E COMPRAR");
    bool coz_max = f.n_cozinheiros >= MAX_FUNC, gar_max = f.n_garcons >= MAX_FUNC;
    bool fog_max = f.n_fogoes >= MAX_FOGOES;
    int c_coz = custo_cozinheiro(f.n_cozinheiros), c_gar = custo_garcom(f.n_garcons);
    int c_fog = custo_fogao(f.n_fogoes);
    t += linha(comando('1', "Contratar cozinheiro", preco_texto(coz_max, c_coz), !coz_max && f.dinheiro >= c_coz) + "  " +
               comando('2', "Contratar garçom", preco_texto(gar_max, c_gar), !gar_max && f.dinheiro >= c_gar));
    t += linha(comando('3', "Comprar fogão", preco_texto(fog_max, c_fog), !fog_max && f.dinheiro >= c_fog) + "  " +
               comando('4', "Contratar comprador", f.tem_comprador ? "OK" : "R$ " + to_string(CUSTO_COMPRADOR),
                       !f.tem_comprador && f.dinheiro >= CUSTO_COMPRADOR));
    t += linha(comando('5', "Alimento base +" + to_string(TAM_LOTE), "R$ " + to_string(CUSTO_LOTE), f.dinheiro >= CUSTO_LOTE) + "  " +
               CINZA + "[Q] Sair" + RESET);

    // Eventos
    t += separador("ÚLTIMOS EVENTOS");
    for (int i = 0; i < 4; i++) {
        int pos = i - (4 - (int)f.eventos.size());     // alinha os eventos embaixo
        if (pos < 0) t += linha("");
        else t += linha((pos == (int)f.eventos.size() - 1 ? "" : CINZA) + f.eventos[pos] + RESET);
    }
    t += moldura_base();
    t += "\033[J";          // limpa o que sobrou abaixo
    escrever_tela(t);
}

// ---------------- Tela de abertura ----------------

bool tela_titulo() {
    const char* over[4] = {
        R"(  _____   _____ ___ )",
        R"( / _ \ \ / / __| _ \)",
        R"(| (_) \ V /| _||   /)",
        R"( \___/ \_/ |___|_|_\)",
    };
    const char* concurrent[4] = {
        R"(  ___ ___  _  _  ___ _   _ ___ ___ ___ _  _ _____ )",
        R"( / __/ _ \| \| |/ __| | | | _ \ _ \ __| \| |_   _|)",
        R"(| (_| (_) | .` | (__| |_| |   /   / _|| .` | | |  )",
        R"( \___\___/|_|\_|\___|\___/|_|_\_|_\___|_|\_| |_|  )",
    };

    int linhas, colunas;
    tamanho_terminal(linhas, colunas);
    bool pequeno = linhas < 28 || colunas < 70;

    string t = "\033[H\033[2J\n";
    for (int i = 0; i < 4; i++) t += "   " + BOLD + AMARELO + over[i] + RESET + "\n";
    for (int i = 0; i < 4; i++) t += "   " + BOLD + CIANO + concurrent[i] + RESET + "\n";
    t += "\n   Gerencie a cozinha, contrate sua equipe e não deixe a fila crescer!\n\n";
    t += "   " + BOLD + "COMO JOGAR" + RESET + "\n";
    t += "   • Clientes chegam sem parar e fazem pedidos.\n";
    t += "   • Cozinheiros usam alimento base + um fogão para preparar os pratos.\n";
    t += "   • Garçons levam os pratos do balcão até o cliente e recebem o pagamento.\n";
    t += "   • Com o dinheiro, contrate mais gente, compre fogões e reponha o estoque.\n";
    t += "   • Entregue " + to_string(META_PRATOS) + " pratos para vencer.  " +
         to_string(MAX_PERDIDOS) + " clientes perdidos e o restaurante fecha!\n\n";
    t += "   " + BOLD + "TECLAS" + RESET + "   1 cozinheiro   2 garçom   3 fogão   4 comprador   5 alimento   Q sair\n\n";
    if (pequeno)
        t += "   " + AMARELO + "Aumente a janela do terminal (mínimo 70 colunas x 28 linhas) antes de começar." + RESET + "\n\n";
    t += "   " + VERDE + "Pressione ENTER para começar" + RESET + "\n";
    escrever_tela(t);

    while (true) {
        int c = ler_tecla(200);
        if (c == '\n' || c == '\r') return true;
        if (c == 'q' || c == 'Q') return false;
    }
}

// ---------------- Tela final ----------------

void tela_final(bool venceu, const Foto& f) {
    string t = "\033[H\033[2J\n\n";
    if (venceu) {
        t += "   " + BOLD + VERDE + "★ VITÓRIA! ★" + RESET + "\n\n";
        t += "   O restaurante virou sucesso de público e de crítica!\n\n";
    } else {
        t += "   " + BOLD + VERMELHO + "✖ GAME OVER ✖" + RESET + "\n\n";
        t += "   Muitos clientes foram embora e o restaurante fechou as portas...\n\n";
    }
    t += "   Pratos entregues ..... " + to_string(min(f.entregues, META_PRATOS)) + " / " + to_string(META_PRATOS) + "\n";
    t += "   Clientes perdidos .... " + to_string(f.perdidos) + " / " + to_string(MAX_PERDIDOS) + "\n";
    t += "   Dinheiro no caixa .... R$ " + to_string(f.dinheiro) + "\n";
    t += "   Equipe final ......... " + to_string(f.n_cozinheiros) + " cozinheiro(s), " +
         to_string(f.n_garcons) + " garçom(ns), " + to_string(f.n_fogoes) + " fogão(ões)" +
         (f.tem_comprador ? ", 1 comprador" : "") + "\n\n";
    t += "   " + CINZA + "Pressione qualquer tecla para sair" + RESET + "\n";
    escrever_tela(t);
    while (ler_tecla(200) == -1) {}
}

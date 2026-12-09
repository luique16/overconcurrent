// gui.cpp - Versao com interface grafica (raylib) do OverConcurrent
//
// As THREADS e os SEMAFOROS sao exatamente os mesmos da versao de terminal
// (cliente.cpp, cozinheiro.cpp, garcom.cpp, comprador.cpp, estado.cpp).
// Este arquivo so roda na thread principal e faz duas coisas por quadro:
//   1) tira uma Foto do estado compartilhado (com a Trava, rapidinho);
//   2) desenha a cozinha a partir dessa foto, sem segurar o mutex.
// Os bonecos andam sozinhos ate o lugar que corresponde a etapa de cada
// funcionario (ex.: "esperando fogao" = fila atras dos fogoes).
//
// Compilar:  make gui        Jogar:  ./overconcurrent_gui

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "raylib.h"
#include "raymath.h"

#include "acoes.h"
#include "estado.h"
#include "funcionarios.h"

using namespace std;

// ============================================================
//  Layout e cores
// ============================================================

const int LARGURA = 1280, ALTURA = 800;
const float TOPO_CENA = 64, FIM_CENA = 560;          // faixa da cena animada

const float BALCAO_X = 522, BALCAO_W = 36, BALCAO_Y0 = 130, BALCAO_Y1 = 450;
const float FOGAO_X0 = 730, FOGAO_PASSO = 150, FOGAO_Y = 458, FOGAO_W = 110, FOGAO_H = 70;
const Rectangle DESPENSA = {1090, 80, 172, 150};
const Rectangle QUADRO_PEDIDOS = {640, 72, 260, 34};
const int N_MESAS = 8;

const Vector2 PORTA_SALAO = {-40, 490};
const Vector2 PORTA_FUNDOS = {1330, 335};

const Color FUNDO        = {38, 30, 26, 255};
const Color CHAO_SALAO   = {222, 196, 160, 255};
const Color CHAO_SALAO2  = {210, 182, 145, 255};
const Color CHAO_COZINHA = {232, 236, 238, 255};
const Color CHAO_COZ2    = {214, 220, 224, 255};
const Color MADEIRA      = {139, 94, 60, 255};
const Color MADEIRA_ESC  = {96, 62, 38, 255};
const Color PAINEL       = {56, 44, 38, 255};
const Color PAINEL_BORDA = {92, 74, 62, 255};
const Color TEXTO        = {245, 238, 228, 255};
const Color TEXTO_FRACO  = {180, 166, 150, 255};
const Color DOURADO      = {255, 196, 64, 255};
const Color VERDE_OK     = {92, 184, 92, 255};
const Color VERMELHO_X   = {220, 72, 60, 255};
const Color AMBAR        = {255, 176, 46, 255};

const Color CORES_CLIENTES[] = {
    {240, 128, 128, 255}, {126, 200, 227, 255}, {186, 140, 220, 255}, {250, 200, 90, 255},
    {130, 210, 150, 255}, {244, 160, 200, 255}, {255, 160, 100, 255}, {150, 170, 240, 255},
};
const Color COR_COZINHEIRO = {255, 214, 170, 255};
const Color COR_GARCOM     = {92, 120, 170, 255};
const Color COR_COMPRADOR  = {120, 170, 110, 255};

// ============================================================
//  Texto (fonte com acentos; a padrao da raylib so tem ASCII)
// ============================================================

static Font fonte, fonte_negrito;

static void carregar_fontes() {
    const char* letras =
        " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
        "abcdefghijklmnopqrstuvwxyz{|}~áàâãéêíóôõúüçÁÀÂÃÉÊÍÓÔÕÚÇ×•→…";
    int n = 0;
    int* codigos = LoadCodepoints(letras, &n);
    auto carregar = [&](const char* nome, int tamanho) {
        string caminho = string(GetApplicationDirectory()) + "assets/" + nome;
        if (!FileExists(caminho.c_str())) caminho = string("assets/") + nome;
        if (!FileExists(caminho.c_str())) return GetFontDefault();
        Font f = LoadFontEx(caminho.c_str(), tamanho, codigos, n);
        SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
        return f;
    };
    fonte = carregar("DejaVuSans.ttf", 32);
    fonte_negrito = carregar("DejaVuSans-Bold.ttf", 48);
    UnloadCodepoints(codigos);
}

static float largura_texto(const string& s, float tam, bool negrito = false) {
    return MeasureTextEx(negrito ? fonte_negrito : fonte, s.c_str(), tam, 0).x;
}

static void texto(const string& s, float x, float y, float tam, Color cor, bool negrito = false) {
    DrawTextEx(negrito ? fonte_negrito : fonte, s.c_str(), {x, y}, tam, 0, cor);
}

static void texto_centro(const string& s, float cx, float y, float tam, Color cor, bool negrito = false) {
    texto(s, cx - largura_texto(s, tam, negrito) / 2, y, tam, cor, negrito);
}

// ============================================================
//  Desenhos basicos
// ============================================================

// raylib descarta triangulos na ordem "errada"; desenhando as duas, sempre aparece
static void triangulo(Vector2 a, Vector2 b, Vector2 c, Color cor) {
    DrawTriangle(a, b, c, cor);
    DrawTriangle(a, c, b, cor);
}

static void retangulo_tracejado(Rectangle r, Color cor) {
    const float traco = 8, espaco = 6;
    for (float x = r.x; x < r.x + r.width; x += traco + espaco) {
        float fim = min(x + traco, r.x + r.width);
        DrawLineEx({x, r.y}, {fim, r.y}, 2, cor);
        DrawLineEx({x, r.y + r.height}, {fim, r.y + r.height}, 2, cor);
    }
    for (float y = r.y; y < r.y + r.height; y += traco + espaco) {
        float fim = min(y + traco, r.y + r.height);
        DrawLineEx({r.x, y}, {r.x, fim}, 2, cor);
        DrawLineEx({r.x + r.width, y}, {r.x + r.width, fim}, 2, cor);
    }
}

static void caixa_alimento(float x, float y, float escala = 1) {
    Rectangle r = {x, y, 24 * escala, 18 * escala};
    DrawRectangleRec(r, {196, 140, 80, 255});
    DrawRectangleLinesEx(r, 1.5f, {120, 80, 40, 255});
    DrawLineEx({x, y + r.height / 2}, {x + r.width, y + r.height / 2}, 1, {150, 100, 55, 255});
    DrawCircleV({x + r.width * 0.3f, y + r.height * 0.3f}, 2.5f * escala, {230, 80, 60, 255});
    DrawCircleV({x + r.width * 0.65f, y + r.height * 0.35f}, 2.5f * escala, {120, 190, 80, 255});
}

static void prato(Vector2 c, float r = 9) {
    DrawCircleV(c, r, RAYWHITE);
    DrawCircleLinesV(c, r, {170, 170, 170, 255});
    DrawCircleV({c.x - 2, c.y - 1}, r * 0.45f, {214, 120, 60, 255});
    DrawCircleV({c.x + 3, c.y + 2}, r * 0.3f, {110, 180, 80, 255});
}

static void ticket(Vector2 p) {
    DrawRectangleRec({p.x, p.y, 12, 16}, RAYWHITE);
    DrawRectangleLinesEx({p.x, p.y, 12, 16}, 1, {160, 160, 160, 255});
    for (int i = 0; i < 3; i++) DrawLineEx({p.x + 2, p.y + 4 + i * 4.0f}, {p.x + 10, p.y + 4 + i * 4.0f}, 1, GRAY);
}

static void balao(Vector2 cabeca, const string& s, Color fundo, Color cor_texto) {
    float tam = 14, w = largura_texto(s, tam) + 14, h = 22;
    Rectangle r = {cabeca.x - w / 2, cabeca.y - h - 8, w, h};
    triangulo({cabeca.x - 5, r.y + h - 1}, {cabeca.x + 5, r.y + h - 1}, {cabeca.x, r.y + h + 6}, fundo);
    DrawRectangleRounded(r, 0.5f, 8, fundo);
    texto(s, r.x + 7, r.y + 3, tam, cor_texto);
}

// ============================================================
//  Bonecos
// ============================================================

enum class Tipo { CLIENTE, COZINHEIRO, GARCOM, COMPRADOR };
enum class Humor { NORMAL, BRAVO, FELIZ };

struct Boneco {
    Vector2 pos{}, alvo{};
    bool existe = false, andando = false;
    float passo = 0;            // fase da animacao das pernas

    void mover(float dt, float velocidade) {
        pos = Vector2MoveTowards(pos, alvo, velocidade * dt);
        andando = Vector2Distance(pos, alvo) > 0.5f;
        if (andando) passo += dt * 14;
    }
};

static void desenhar_boneco(const Boneco& b, Color cor, Tipo tipo, Humor humor = Humor::NORMAL) {
    float pulo = b.andando ? fabsf(sinf(b.passo)) * 3 : 0;
    Vector2 c = {b.pos.x, b.pos.y - pulo};

    DrawEllipse((int)b.pos.x, (int)b.pos.y + 18, 16, 5, Fade(BLACK, 0.18f));
    float pe = b.andando ? sinf(b.passo) * 4 : 0;
    DrawEllipse((int)(b.pos.x - 7), (int)(b.pos.y + 15 + pe), 6, 4, ColorBrightness(cor, -0.45f));
    DrawEllipse((int)(b.pos.x + 7), (int)(b.pos.y + 15 - pe), 6, 4, ColorBrightness(cor, -0.45f));

    DrawCircleV(c, 17, cor);
    DrawCircleLinesV(c, 17, ColorBrightness(cor, -0.35f));

    // olhos
    DrawCircleV({c.x - 6, c.y - 4}, 4.5f, WHITE);
    DrawCircleV({c.x + 6, c.y - 4}, 4.5f, WHITE);
    DrawCircleV({c.x - 5.5f, c.y - 3.5f}, 2.2f, BLACK);
    DrawCircleV({c.x + 6.5f, c.y - 3.5f}, 2.2f, BLACK);

    Color boca = ColorBrightness(cor, -0.6f);
    if (humor == Humor::BRAVO) {
        DrawLineEx({c.x - 10, c.y - 12}, {c.x - 3, c.y - 9}, 2, boca);
        DrawLineEx({c.x + 10, c.y - 12}, {c.x + 3, c.y - 9}, 2, boca);
        DrawRing({c.x, c.y + 9}, 4, 5.5f, 200, 340, 12, boca);
    } else if (humor == Humor::FELIZ) {
        DrawCircleSector({c.x, c.y + 3}, 6, 0, 180, 12, boca);
    } else {
        DrawRing({c.x, c.y + 2}, 4, 5.5f, 30, 150, 12, boca);
    }

    if (tipo == Tipo::COZINHEIRO) {               // chapeu de chef
        DrawRectangleRec({c.x - 10, c.y - 27, 20, 10}, WHITE);
        DrawCircleV({c.x - 8, c.y - 29}, 6, WHITE);
        DrawCircleV({c.x, c.y - 32}, 7, WHITE);
        DrawCircleV({c.x + 8, c.y - 29}, 6, WHITE);
        DrawRectangleLinesEx({c.x - 10, c.y - 27, 20, 10}, 1, LIGHTGRAY);
    } else if (tipo == Tipo::GARCOM) {            // gravata borboleta
        triangulo({c.x, c.y + 11}, {c.x - 7, c.y + 7}, {c.x - 7, c.y + 15}, BLACK);
        triangulo({c.x, c.y + 11}, {c.x + 7, c.y + 7}, {c.x + 7, c.y + 15}, BLACK);
        DrawCircleV({c.x, c.y + 11}, 2, MAROON);
    } else if (tipo == Tipo::COMPRADOR) {         // bone
        DrawCircleSector({c.x, c.y - 12}, 13, 180, 360, 16, {200, 70, 50, 255});
        DrawRectangleRec({c.x, c.y - 14, 18, 4}, {170, 55, 40, 255});
    }
}

static void etiqueta(Vector2 pos, const string& s) {
    float w = largura_texto(s, 12) + 8;
    DrawRectangleRounded({pos.x - w / 2, pos.y + 24, w, 16}, 0.5f, 6, Fade(BLACK, 0.45f));
    texto_centro(s, pos.x, pos.y + 25, 12, WHITE);
}

// ============================================================
//  Clientes vistos na tela
// ============================================================

enum class EstadoCliente { FILA, MESA, SAINDO_BRAVO, SAINDO_FELIZ };
enum class FaseMesa { NA_COZINHA, NO_BALCAO, A_CAMINHO };

struct ClienteVis {
    int id;
    Boneco b;
    EstadoCliente estado = EstadoCliente::FILA;
    FaseMesa fase = FaseMesa::NA_COZINHA;
    int mesa = -1;
    float paciencia = 0;        // 0 = acabou de chegar, 1 = vai desistir
};

struct Flutuante {
    string s;
    Vector2 pos;
    Color cor;
    float vida = 1.6f;
};

static Vector2 pos_fila(int k) {
    int linha = k / 10, coluna = min(k % 10, 9);
    if (linha > 1) linha = 1;
    return {478.0f - coluna * 44, 512.0f - linha * 46};
}
static Vector2 pos_mesa(int m) { return {170.0f + (m % 2) * 190, 140.0f + (m / 2) * 78}; }
static Vector2 assento(int m) { Vector2 p = pos_mesa(m); return {p.x - 44, p.y - 4}; }
static Vector2 lado_garcom(int m) { Vector2 p = pos_mesa(m); return {p.x + 44, p.y - 4}; }

static float y_vaga_balcao(int k) {
    float passo = (BALCAO_Y1 - BALCAO_Y0) / CAPACIDADE_BALCAO;
    return BALCAO_Y0 + passo * (k + 0.5f);
}
static Rectangle ret_fogao(int k) { return {FOGAO_X0 + k * FOGAO_PASSO, FOGAO_Y, FOGAO_W, FOGAO_H}; }

// ============================================================
//  A cena: guarda a parte "visual" que as threads nao precisam saber
// ============================================================

struct Cena {
    Boneco coz[MAX_FUNC], gar[MAX_FUNC], comp;
    int fogao_do_coz[MAX_FUNC];
    Etapa etapa_ant_comp = Etapa::PARADO;
    bool comp_carregando = false;
    vector<ClienteVis> clientes;
    bool mesa_ocupada[N_MESAS] = {};
    int perdidos_ant = 0, fogoes_ant = FOGOES_INICIAL;
    float surgiu_fogao[MAX_FOGOES] = {};
    vector<Flutuante> flutuantes;
    double t = 0;

    Cena() {
        for (int i = 0; i < MAX_FUNC; i++) {
            fogao_do_coz[i] = -1;
        }
    }

    ClienteVis* achar(int id) {
        for (auto& c : clientes) if (c.id == id) return &c;
        return nullptr;
    }

    int mesa_livre() {
        for (int m = 0; m < N_MESAS; m++) if (!mesa_ocupada[m]) { mesa_ocupada[m] = true; return m; }
        return -1;
    }

    void flutuar(const string& s, Vector2 pos, Color cor) { flutuantes.push_back({s, pos, cor}); }

    void atualizar(const Foto& f, float dt) {
        t += dt;
        atualizar_clientes(f, dt);
        atualizar_cozinheiros(f, dt);
        atualizar_garcons(f, dt);
        atualizar_comprador(f, dt);

        for (int k = fogoes_ant; k < f.n_fogoes; k++) surgiu_fogao[k] = (float)t;
        fogoes_ant = f.n_fogoes;

        for (auto& fl : flutuantes) { fl.vida -= dt; fl.pos.y -= 30 * dt; }
        flutuantes.erase(remove_if(flutuantes.begin(), flutuantes.end(),
                                   [](const Flutuante& fl) { return fl.vida <= 0; }), flutuantes.end());
    }

    void atualizar_clientes(const Foto& f, float dt) {
        auto cozinheiro_tem = [&](int id) {
            for (int i = 0; i < f.n_cozinheiros; i++) if (f.status_cozinheiro[i].pedido == id) return true;
            return false;
        };
        auto garcom_tem = [&](int id) {
            for (int j = 0; j < f.n_garcons; j++) if (f.status_garcom[j].pedido == id) return true;
            return false;
        };
        auto esta_na_fila = [&](int id) {
            for (auto& c : f.fila) if (c.id == id) return true;
            return false;
        };

        // Clientes novos entram pela porta
        for (auto& c : f.fila) {
            if (achar(c.id)) continue;
            ClienteVis novo{c.id, {}};
            novo.b.pos = {PORTA_SALAO.x, 512};
            novo.b.existe = true;
            clientes.push_back(novo);
        }

        // Cliente que chegou e teve o pedido pego por um cozinheiro antes de a tela
        // ve-lo na fila (acontece quando um cozinheiro ja estava esperando pedido)
        for (int i = 0; i < f.n_cozinheiros; i++) {
            int id = f.status_cozinheiro[i].pedido;
            if (id == 0 || achar(id)) continue;
            ClienteVis novo{id, {}};
            novo.b.pos = {PORTA_SALAO.x, 512};
            novo.b.existe = true;
            novo.estado = EstadoCliente::MESA;
            novo.mesa = mesa_livre();
            clientes.push_back(novo);
        }

        // Quem saiu da fila: ou um cozinheiro pegou o pedido (vai sentar), ou desistiu
        int perdas = f.perdidos - perdidos_ant;
        perdidos_ant = f.perdidos;
        for (auto& c : clientes) {
            if (c.estado != EstadoCliente::FILA || esta_na_fila(c.id)) continue;
            if (!cozinheiro_tem(c.id) && perdas > 0) {
                perdas--;
                c.estado = EstadoCliente::SAINDO_BRAVO;
                flutuar("foi embora!", {c.b.pos.x - 30, c.b.pos.y - 50}, VERMELHO_X);
            } else {
                c.estado = EstadoCliente::MESA;
                c.fase = FaseMesa::NA_COZINHA;
                c.mesa = mesa_livre();
            }
        }

        // Cada pedido passa de mao em mao: cozinheiro -> balcao -> garcom -> cliente
        for (auto& c : clientes) {
            if (c.estado != EstadoCliente::MESA) continue;
            if (garcom_tem(c.id)) c.fase = FaseMesa::A_CAMINHO;
            else if (c.fase == FaseMesa::A_CAMINHO) {
                // o garcom soltou o pedido = entregou e recebeu
                c.estado = EstadoCliente::SAINDO_FELIZ;
                if (c.mesa >= 0) mesa_ocupada[c.mesa] = false;
                flutuar("+R$ " + to_string(PRECO_PRATO), {c.b.pos.x - 20, c.b.pos.y - 50}, DOURADO);
            } else if (!cozinheiro_tem(c.id)) c.fase = FaseMesa::NO_BALCAO;
        }

        // Alvos de cada cliente
        for (size_t k = 0; k < f.fila.size(); k++) {
            ClienteVis* c = achar(f.fila[k].id);
            c->b.alvo = pos_fila((int)k);
            c->paciencia = min(1.0f, f.fila[k].espera_ms / (float)PACIENCIA_MS);
        }
        for (auto& c : clientes) {
            if (c.estado == EstadoCliente::MESA) c.b.alvo = c.mesa >= 0 ? assento(c.mesa) : Vector2{330, 440};
            if (c.estado == EstadoCliente::SAINDO_BRAVO || c.estado == EstadoCliente::SAINDO_FELIZ) {
                c.b.alvo = PORTA_SALAO;
            }
        }
        for (auto& c : clientes) c.b.mover(dt, c.estado >= EstadoCliente::SAINDO_BRAVO ? 170 : 210);

        clientes.erase(remove_if(clientes.begin(), clientes.end(), [](const ClienteVis& c) {
            return c.estado >= EstadoCliente::SAINDO_BRAVO && c.b.pos.x <= PORTA_SALAO.x + 1;
        }), clientes.end());
    }

    void atualizar_cozinheiros(const Foto& f, float dt) {
        for (int i = 0; i < f.n_cozinheiros; i++) {
            Boneco& b = coz[i];
            if (!b.existe) { b.existe = true; b.pos = PORTA_FUNDOS; }
            Etapa e = f.status_cozinheiro[i].etapa;

            // Qual fogao este cozinheiro esta usando (so para desenhar; o semaforo nao tem "numero")
            if (e != Etapa::COZINHANDO) fogao_do_coz[i] = -1;
            else if (fogao_do_coz[i] < 0) {
                for (int k = 0; k < f.n_fogoes && fogao_do_coz[i] < 0; k++) {
                    bool usado = false;
                    for (int j = 0; j < f.n_cozinheiros; j++) if (j != i && fogao_do_coz[j] == k) usado = true;
                    if (!usado) fogao_do_coz[i] = k;
                }
            }

            int fila = 0;       // quantos cozinheiros antes deste esperam a mesma coisa
            for (int j = 0; j < i; j++) if (f.status_cozinheiro[j].etapa == e) fila++;

            switch (e) {
                case Etapa::ESPERA_ALIMENTO: b.alvo = {1050.0f - fila * 84, 165}; break;
                case Etapa::ESPERA_PEDIDO:   b.alvo = {690.0f + fila * 84, 150}; break;
                case Etapa::ESPERA_BALCAO:   b.alvo = {602, y_vaga_balcao(0) + fila * 80}; break;
                case Etapa::ESPERA_FOGAO:    b.alvo = {665, 424.0f - fila * 76}; break;
                case Etapa::COZINHANDO: {
                    Rectangle r = ret_fogao(max(0, fogao_do_coz[i]));
                    b.alvo = {r.x + r.width / 2, r.y - 34};
                    break;
                }
                default: b.alvo = {900, 300}; break;
            }
            b.mover(dt, 260);
        }
    }

    void atualizar_garcons(const Foto& f, float dt) {
        for (int j = 0; j < f.n_garcons; j++) {
            Boneco& b = gar[j];
            if (!b.existe) { b.existe = true; b.pos = PORTA_SALAO; }
            int pedido = f.status_garcom[j].pedido;

            if (pedido != 0) {
                ClienteVis* c = achar(pedido);
                b.alvo = (c && c->mesa >= 0) ? lado_garcom(c->mesa) : Vector2{420, 300};
            } else {
                b.alvo = {486, y_vaga_balcao(0) - 40 + j * 80.0f};
            }
            b.mover(dt, 240);
        }
    }

    void atualizar_comprador(const Foto& f, float dt) {
        if (!f.tem_comprador) return;
        if (!comp.existe) { comp.existe = true; comp.pos = PORTA_FUNDOS; }
        Etapa e = f.status_comprador.etapa;
        if (etapa_ant_comp == Etapa::NO_MERCADO && e != Etapa::NO_MERCADO) comp_carregando = true;
        etapa_ant_comp = e;

        Vector2 casa = {1215, 275};
        comp.alvo = e == Etapa::NO_MERCADO ? PORTA_FUNDOS : casa;
        comp.mover(dt, 220);
        if (comp_carregando && !comp.andando) comp_carregando = false;
    }

    // --------------------------------------------------------
    //  Desenho
    // --------------------------------------------------------

    void desenhar(const Foto& f) {
        desenhar_ambiente(f);

        // Desenha os bonecos de cima para baixo (quem esta mais embaixo fica na frente)
        vector<pair<float, function<void()>>> fila_desenho;

        for (auto& c : clientes) {
            fila_desenho.push_back({c.b.pos.y, [&c]() {
                Color cor = CORES_CLIENTES[c.id % 8];
                Humor h = c.estado == EstadoCliente::SAINDO_BRAVO ? Humor::BRAVO
                        : c.estado == EstadoCliente::SAINDO_FELIZ ? Humor::FELIZ
                        : (c.estado == EstadoCliente::FILA && c.paciencia > 0.7f) ? Humor::BRAVO
                        : Humor::NORMAL;
                desenhar_boneco(c.b, cor, Tipo::CLIENTE, h);
                if (c.estado == EstadoCliente::FILA) {
                    Rectangle barra = {c.b.pos.x - 15, c.b.pos.y - 30, 30, 5};
                    DrawRectangleRec(barra, Fade(BLACK, 0.35f));
                    Color corb = c.paciencia < 0.5f ? VERDE_OK : c.paciencia < 0.8f ? AMBAR : VERMELHO_X;
                    DrawRectangleRec({barra.x, barra.y, barra.width * (1 - c.paciencia), barra.height}, corb);
                }
            }});
        }

        for (int i = 0; i < f.n_cozinheiros; i++) {
            if (!coz[i].existe) continue;
            fila_desenho.push_back({coz[i].pos.y, [this, &f, i]() {
                const Boneco& b = coz[i];
                const Status& s = f.status_cozinheiro[i];
                desenhar_boneco(b, COR_COZINHEIRO, Tipo::COZINHEIRO);
                bool tem_alimento = s.etapa == Etapa::ESPERA_PEDIDO || s.etapa == Etapa::ESPERA_BALCAO ||
                                    s.etapa == Etapa::ESPERA_FOGAO || s.etapa == Etapa::COZINHANDO;
                if (tem_alimento && s.etapa != Etapa::COZINHANDO) caixa_alimento(b.pos.x + 12, b.pos.y - 2, 0.7f);
                if (s.pedido != 0 && s.etapa != Etapa::COZINHANDO) ticket({b.pos.x - 26, b.pos.y - 4});
                etiqueta(b.pos, "Coz " + to_string(i + 1));
            }});
        }

        for (int j = 0; j < f.n_garcons; j++) {
            if (!gar[j].existe) continue;
            fila_desenho.push_back({gar[j].pos.y, [this, &f, j]() {
                const Boneco& b = gar[j];
                desenhar_boneco(b, COR_GARCOM, Tipo::GARCOM);
                if (f.status_garcom[j].pedido != 0 && b.andando) prato({b.pos.x + 20, b.pos.y - 6});
                etiqueta(b.pos, "Garçom " + to_string(j + 1));
            }});
        }

        if (f.tem_comprador && comp.existe && comp.pos.x < 1300) {
            fila_desenho.push_back({comp.pos.y, [this]() {
                desenhar_boneco(comp, COR_COMPRADOR, Tipo::COMPRADOR);
                if (comp_carregando) {
                    caixa_alimento(comp.pos.x - 12, comp.pos.y - 2, 0.8f);
                    caixa_alimento(comp.pos.x - 10, comp.pos.y - 16, 0.8f);
                }
                etiqueta(comp.pos, "Comprador");
            }});
        }

        sort(fila_desenho.begin(), fila_desenho.end(),
             [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& [y, desenho] : fila_desenho) desenho();

        desenhar_baloes(f);

        for (auto& fl : flutuantes) {
            float a = min(1.0f, fl.vida);
            texto(fl.s, fl.pos.x + 1, fl.pos.y + 1, 18, Fade(BLACK, 0.5f * a), true);
            texto(fl.s, fl.pos.x, fl.pos.y, 18, Fade(fl.cor, a), true);
        }
    }

    void desenhar_baloes(const Foto& f) {
        // Balao amarelo = a thread esta BLOQUEADA no semaforo esperando aquele recurso
        for (int i = 0; i < f.n_cozinheiros; i++) {
            if (!coz[i].existe || coz[i].andando) continue;
            const char* s = nullptr;
            switch (f.status_cozinheiro[i].etapa) {
                case Etapa::ESPERA_ALIMENTO: s = "alimento?"; break;
                case Etapa::ESPERA_PEDIDO:   s = "pedido?"; break;
                case Etapa::ESPERA_BALCAO:   s = "vaga no balcão?"; break;
                case Etapa::ESPERA_FOGAO:    s = "fogão?"; break;
                default: break;
            }
            if (s) balao({coz[i].pos.x, coz[i].pos.y - 36}, s, AMBAR, BLACK);
        }
        for (int j = 0; j < f.n_garcons; j++) {
            if (!gar[j].existe || gar[j].andando) continue;
            if (f.status_garcom[j].etapa == Etapa::ESPERA_PRATO)
                balao({gar[j].pos.x, gar[j].pos.y - 22}, "prato?", AMBAR, BLACK);
        }
        if (f.tem_comprador && comp.existe && !comp.andando && f.status_comprador.etapa == Etapa::VIGIANDO)
            balao({comp.pos.x, comp.pos.y - 30}, "vigiando", Fade(WHITE, 0.85f), DARKGRAY);
    }

    void desenhar_ambiente(const Foto& f) {
        // pisos
        for (int x = 0; x < (int)BALCAO_X; x += 40)
            DrawRectangle(x, (int)TOPO_CENA, 40, (int)(FIM_CENA - TOPO_CENA), (x / 40) % 2 ? CHAO_SALAO : CHAO_SALAO2);
        for (int y = (int)TOPO_CENA; y < (int)FIM_CENA; y += 40)
            for (int x = (int)(BALCAO_X + BALCAO_W); x < LARGURA; x += 40)
                DrawRectangle(x, y, 40, 40, ((x + y) / 40) % 2 ? CHAO_COZINHA : CHAO_COZ2);

        // paredes e portas
        DrawRectangle(0, (int)TOPO_CENA, LARGURA, 6, MADEIRA_ESC);
        DrawRectangle(0, (int)FIM_CENA - 6, LARGURA, 6, MADEIRA_ESC);
        DrawRectangle(0, (int)TOPO_CENA, 6, 400, MADEIRA_ESC);
        DrawRectangle(LARGURA - 6, (int)TOPO_CENA, 6, 236, MADEIRA_ESC);
        DrawRectangle(LARGURA - 6, 372, 6, (int)FIM_CENA - 372, MADEIRA_ESC);
        texto("entrada", 10, 538 - 64, 12, MADEIRA_ESC);
        texto("fundos", LARGURA - 50, 378, 12, {120, 120, 120, 255});

        texto("SALÃO", 16, TOPO_CENA + 12, 18, Fade(MADEIRA_ESC, 0.7f), true);
        texto("COZINHA", 930, TOPO_CENA + 12, 18, Fade(DARKGRAY, 0.5f), true);

        // mesas
        for (int m = 0; m < N_MESAS; m++) {
            Vector2 p = pos_mesa(m);
            DrawCircleV({p.x, p.y + 4}, 26, Fade(BLACK, 0.15f));
            DrawCircleV(p, 26, MADEIRA);
            DrawCircleLinesV(p, 26, MADEIRA_ESC);
            DrawCircleV(p, 18, {160, 112, 74, 255});
        }
        // pratos que ja chegaram nas mesas
        for (auto& c : clientes)
            if (c.estado == EstadoCliente::MESA && c.mesa >= 0 && c.fase == FaseMesa::A_CAMINHO) {
                for (int j = 0; j < f.n_garcons; j++)
                    if (f.status_garcom[j].pedido == c.id && !gar[j].andando) prato(pos_mesa(c.mesa), 11);
            }

        // fila
        texto("fila", 440, 538 - 4, 12, MADEIRA_ESC);

        // balcao [SEMAFOROS 4 e 5]
        Rectangle balcao = {BALCAO_X, BALCAO_Y0 - 20, BALCAO_W, BALCAO_Y1 - BALCAO_Y0 + 40};
        DrawRectangleRec({balcao.x + 3, balcao.y + 5, balcao.width, balcao.height}, Fade(BLACK, 0.2f));
        DrawRectangleRec(balcao, {170, 120, 80, 255});
        DrawRectangleLinesEx(balcao, 2, MADEIRA_ESC);
        texto_centro("Balcão", BALCAO_X + BALCAO_W / 2, BALCAO_Y0 - 42, 14, MADEIRA_ESC, true);
        int reservadas = 0;
        for (int i = 0; i < f.n_cozinheiros; i++) {
            Etapa e = f.status_cozinheiro[i].etapa;
            if (e == Etapa::ESPERA_FOGAO || e == Etapa::COZINHANDO) reservadas++;
        }
        for (int k = 0; k < CAPACIDADE_BALCAO; k++) {
            Vector2 c = {BALCAO_X + BALCAO_W / 2, y_vaga_balcao(k)};
            if (k < f.qtd_balcao) prato(c, 13);
            else if (k < f.qtd_balcao + reservadas) {
                retangulo_tracejado({c.x - 14, c.y - 14, 28, 28}, Fade(WHITE, 0.9f));
                texto_centro("reserv.", c.x, c.y + 16, 10, WHITE);
            } else DrawCircleLinesV(c, 13, Fade(WHITE, 0.5f));
        }

        // quadro de pedidos [SEMAFORO 1]
        DrawRectangleRounded(QUADRO_PEDIDOS, 0.2f, 6, {70, 70, 76, 255});
        texto("Pedidos", QUADRO_PEDIDOS.x + 8, QUADRO_PEDIDOS.y + 8, 15, WHITE, true);
        for (int k = 0; k < min(f.qtd_fila, 11); k++) ticket({QUADRO_PEDIDOS.x + 80 + k * 15.0f, QUADRO_PEDIDOS.y + 9});
        if (f.qtd_fila > 11) texto("+" + to_string(f.qtd_fila - 11), QUADRO_PEDIDOS.x + 245, QUADRO_PEDIDOS.y + 9, 13, WHITE);

        // despensa [SEMAFORO 2]
        DrawRectangleRec({DESPENSA.x + 4, DESPENSA.y + 5, DESPENSA.width, DESPENSA.height}, Fade(BLACK, 0.15f));
        DrawRectangleRec(DESPENSA, {120, 90, 70, 255});
        for (int prat = 0; prat < 4; prat++)
            DrawRectangle((int)DESPENSA.x + 6, (int)(DESPENSA.y + 52 + prat * 24), (int)DESPENSA.width - 12, 4, MADEIRA_ESC);
        texto("Despensa: " + to_string(f.qtd_alimento), DESPENSA.x + 8, DESPENSA.y + 6, 15, WHITE, true);
        for (int k = 0; k < min(f.qtd_alimento, 24); k++)
            caixa_alimento(DESPENSA.x + 10 + (k % 6) * 26, DESPENSA.y + 34 + (k / 6) * 24, 1);

        // fogoes [SEMAFORO 3]
        texto("Fogões", FOGAO_X0, FOGAO_Y + FOGAO_H + 4, 14, DARKGRAY, true);
        for (int k = 0; k < MAX_FOGOES; k++) {
            Rectangle r = ret_fogao(k);
            if (k >= f.n_fogoes) {
                retangulo_tracejado(r, Fade(GRAY, 0.8f));
                if (k == f.n_fogoes) texto_centro("tecla 3: R$ " + to_string(custo_fogao(f.n_fogoes)),
                                                  r.x + r.width / 2, r.y + 26, 13, GRAY);
                continue;
            }
            float idade = (float)t - surgiu_fogao[k];
            float escala = surgiu_fogao[k] > 0 && idade < 0.35f ? 0.6f + idade / 0.35f * 0.4f : 1;
            Rectangle e = {r.x + r.width * (1 - escala) / 2, r.y + r.height * (1 - escala) / 2,
                           r.width * escala, r.height * escala};
            DrawRectangleRounded(e, 0.15f, 6, {70, 72, 78, 255});
            DrawRectangleRoundedLinesEx(e, 0.15f, 6, 2, {40, 40, 44, 255});

            bool em_uso = false;
            for (int i = 0; i < f.n_cozinheiros; i++) if (fogao_do_coz[i] == k) em_uso = true;

            for (int q = 0; q < 2; q++) {
                Vector2 boca = {e.x + e.width * (0.28f + q * 0.44f), e.y + e.height * 0.5f};
                DrawCircleV(boca, 14 * escala, {40, 40, 44, 255});
                DrawCircleLinesV(boca, 10 * escala, GRAY);
                if (em_uso && q == 0) {
                    for (int ch = 0; ch < 8; ch++) {
                        float ang = ch * PI / 4 + (float)t * 3;
                        float tremor = 2 * sinf((float)t * 20 + ch);
                        DrawCircleV({boca.x + cosf(ang) * 11, boca.y + sinf(ang) * 11}, 4 + tremor * 0.5f, ORANGE);
                    }
                    DrawCircleV(boca, 11, {50, 50, 54, 255});
                    DrawRectangleRec({boca.x + 10, boca.y - 2, 18, 4}, DARKGRAY);   // cabo da panela
                    DrawCircleV(boca, 7, {214, 120, 60, 255});
                    for (int v = 0; v < 3; v++) {
                        float fase = fmodf((float)t * 0.8f + v * 0.33f, 1.0f);
                        DrawCircleV({boca.x - 6 + v * 6 + sinf((float)t * 3 + v) * 3, boca.y - 16 - fase * 30},
                                    4 + fase * 3, Fade(WHITE, 0.6f * (1 - fase)));
                    }
                }
            }
        }
    }
};

// ============================================================
//  Cabecalho e painel de baixo (loja, semaforos, eventos)
// ============================================================

struct Botao {
    int tecla;
    string nome, preco;
    bool pode;
};

static vector<Botao> botoes_da_loja(const Foto& f) {
    auto preco = [](bool esgotado, const string& msg, int valor) {
        return esgotado ? msg : "R$ " + to_string(valor);
    };
    return {
        {'1', "Contratar cozinheiro", preco(f.n_cozinheiros >= MAX_FUNC, "máx.", custo_cozinheiro(f.n_cozinheiros)),
         f.n_cozinheiros < MAX_FUNC && f.dinheiro >= custo_cozinheiro(f.n_cozinheiros)},
        {'2', "Contratar garçom", preco(f.n_garcons >= MAX_FUNC, "máx.", custo_garcom(f.n_garcons)),
         f.n_garcons < MAX_FUNC && f.dinheiro >= custo_garcom(f.n_garcons)},
        {'3', "Comprar fogão", preco(f.n_fogoes >= MAX_FOGOES, "máx.", custo_fogao(f.n_fogoes)),
         f.n_fogoes < MAX_FOGOES && f.dinheiro >= custo_fogao(f.n_fogoes)},
        {'4', "Contratar comprador", preco(f.tem_comprador, "contratado", CUSTO_COMPRADOR),
         !f.tem_comprador && f.dinheiro >= CUSTO_COMPRADOR},
        {'5', "Comprar +" + to_string(TAM_LOTE) + " de alimento", "R$ " + to_string(CUSTO_LOTE),
         f.dinheiro >= CUSTO_LOTE},
    };
}

static Rectangle ret_botao(int k) { return {28, 606 + k * 38.0f, 396, 32}; }

static void painel(Rectangle r, const string& titulo) {
    DrawRectangleRounded(r, 0.04f, 6, PAINEL);
    DrawRectangleRoundedLinesEx(r, 0.04f, 6, 2, PAINEL_BORDA);
    texto(titulo, r.x + 12, r.y + 8, 17, DOURADO, true);
}

static void desenhar_cabecalho(const Foto& f) {
    DrawRectangle(0, 0, LARGURA, (int)TOPO_CENA, FUNDO);
    texto("OverConcurrent", 18, 14, 32, DOURADO, true);

    // progresso
    float bx = 330, bw = 380;
    texto("Pratos entregues", bx, 8, 14, TEXTO_FRACO);
    DrawRectangleRounded({bx, 28, bw, 22}, 0.5f, 8, {70, 58, 50, 255});
    float p = min(1.0f, f.entregues / (float)META_PRATOS);
    if (p > 0) DrawRectangleRounded({bx, 28, bw * p, 22}, 0.5f, 8, VERDE_OK);
    texto_centro(to_string(f.entregues) + " / " + to_string(META_PRATOS), bx + bw / 2, 30, 17, WHITE, true);

    texto("Dinheiro", 760, 8, 14, TEXTO_FRACO);
    texto("R$ " + to_string(f.dinheiro), 760, 24, 26, DOURADO, true);

    texto("Clientes perdidos", 960, 8, 14, TEXTO_FRACO);
    for (int k = 0; k < MAX_PERDIDOS; k++) {
        Rectangle r = {960 + k * 32.0f, 28, 24, 24};
        DrawRectangleRounded(r, 0.3f, 6, k < f.perdidos ? VERMELHO_X : Color{70, 58, 50, 255});
        if (k < f.perdidos) {
            DrawLineEx({r.x + 6, r.y + 6}, {r.x + 18, r.y + 18}, 3, WHITE);
            DrawLineEx({r.x + 18, r.y + 6}, {r.x + 6, r.y + 18}, 3, WHITE);
        }
    }
}

static void desenhar_loja(const Foto& f) {
    painel({16, 572, 420, 218}, "Loja  (clique ou use as teclas)");
    Vector2 mouse = GetMousePosition();
    auto botoes = botoes_da_loja(f);
    for (int k = 0; k < (int)botoes.size(); k++) {
        Rectangle r = ret_botao(k);
        const Botao& b = botoes[k];
        bool sobre = CheckCollisionPointRec(mouse, r);
        Color fundo = b.pode ? (sobre ? Color{110, 200, 110, 255} : Color{84, 160, 84, 255}) : Color{78, 66, 58, 255};
        DrawRectangleRounded(r, 0.3f, 6, fundo);
        Color cor = b.pode ? WHITE : TEXTO_FRACO;
        DrawRectangleRounded({r.x + 5, r.y + 5, 22, 22}, 0.3f, 6, Fade(BLACK, 0.25f));
        texto_centro(string(1, (char)b.tecla), r.x + 16, r.y + 7, 15, cor, true);
        texto(b.nome, r.x + 36, r.y + 7, 16, cor);
        texto(b.preco, r.x + r.width - 10 - largura_texto(b.preco, 16, true), r.y + 7, 16, cor, true);
    }
}

static void bolinhas(float x, float y, int livres, int total, Color cor) {
    int mostrar = min(total, 10);
    for (int k = 0; k < mostrar; k++) {
        Vector2 c = {x + k * 14.0f, y};
        if (k < livres) DrawCircleV(c, 5, cor);
        else DrawCircleLinesV(c, 5, Fade(cor, 0.6f));
    }
    if (total > 10) texto("+" + to_string(total - 10), x + 142, y - 7, 12, TEXTO_FRACO);
}

static void desenhar_semaforos(const Foto& f) {
    painel({452, 572, 420, 218}, "Semáforos (ao vivo)");
    auto esperando = [&](Etapa e) {
        int n = 0;
        for (int i = 0; i < f.n_cozinheiros; i++) if (f.status_cozinheiro[i].etapa == e) n++;
        for (int j = 0; j < f.n_garcons; j++) if (f.status_garcom[j].etapa == e) n++;
        return n;
    };
    int reservadas = esperando(Etapa::ESPERA_FOGAO) + esperando(Etapa::COZINHANDO);
    int vagas = max(0, CAPACIDADE_BALCAO - f.qtd_balcao - reservadas);
    int fogoes_livres = f.n_fogoes - f.fogoes_ocupados;

    struct Linha { string nome; int valor, total, esperando; Color cor; };
    Linha linhas[] = {
        {"1 pedidos",        f.qtd_fila,      max(f.qtd_fila, 1),  esperando(Etapa::ESPERA_PEDIDO),   Color{126, 200, 227, 255}},
        {"2 alimento",       f.qtd_alimento,  max(f.qtd_alimento, 1), esperando(Etapa::ESPERA_ALIMENTO), Color{214, 160, 90, 255}},
        {"3 fogoes",         fogoes_livres,   f.n_fogoes,          esperando(Etapa::ESPERA_FOGAO),    ORANGE},
        {"4 vagas_balcao",   vagas,           CAPACIDADE_BALCAO,   esperando(Etapa::ESPERA_BALCAO),   Color{186, 140, 220, 255}},
        {"5 pratos_prontos", f.qtd_balcao,    CAPACIDADE_BALCAO,   esperando(Etapa::ESPERA_PRATO),    Color{130, 210, 150, 255}},
    };
    float y = 604;
    for (auto& l : linhas) {
        texto(l.nome, 466, y, 15, TEXTO, true);
        texto(to_string(l.valor), 612, y, 15, l.cor, true);
        bolinhas(646, y + 9, l.valor, l.total, l.cor);
        if (l.esperando > 0) texto(to_string(l.esperando) + " esperando", 790, y + 1, 13, AMBAR);
        y += 28;
    }
    texto("6 mutex_estado", 466, y, 15, TEXTO, true);
    texto("binário: protege dinheiro, filas e status", 612, y + 1, 13, TEXTO_FRACO);
    texto("valor = permissões livres  •  amarelo = threads bloqueadas", 466, y + 26, 12, TEXTO_FRACO);
}

static void desenhar_eventos(const Foto& f) {
    painel({888, 572, 376, 218}, "Últimos eventos");
    float y = 610;
    for (int k = (int)f.eventos.size() - 1; k >= 0; k--) {
        bool novo = k == (int)f.eventos.size() - 1;
        string s = f.eventos[k];
        if (largura_texto(s, 14) > 350) {
            while (!s.empty() && largura_texto(s + "…", 14) > 350) {
                s.pop_back();
                while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back();   // nao corta letra acentuada
                if (!s.empty() && (unsigned char)s.back() >= 0xC0) s.pop_back();
            }
            s += "…";
        }
        texto(s, 902, y, 14, novo ? TEXTO : TEXTO_FRACO);
        y += 26;
    }
    texto("Threads:  1 salão  +  " + to_string(f.n_cozinheiros) + " coz.  +  " + to_string(f.n_garcons) +
              " garç.  +  " + (f.tem_comprador ? "1" : "0") + " comprador",
          902, 740, 13, TEXTO_FRACO);
    texto("Q ou Esc: sair", 902, 762, 13, TEXTO_FRACO);
}

// ============================================================
//  Telas de titulo e de fim
// ============================================================

static bool tela_titulo() {
    Boneco enfeites[3];
    for (int k = 0; k < 3; k++) { enfeites[k].pos = {LARGURA / 2.0f - 90 + k * 90, 300}; }
    while (!WindowShouldClose()) {
        int c = GetCharPressed();
        if (c == 'q' || c == 'Q') return false;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return true;

        float t = (float)GetTime();
        for (auto& b : enfeites) { b.andando = true; b.passo = t * 8; }

        BeginDrawing();
        ClearBackground(FUNDO);
        texto_centro("OverConcurrent", LARGURA / 2.0f, 110, 72, DOURADO, true);
        texto_centro("Gerencie a cozinha, contrate sua equipe e não deixe a fila crescer!", LARGURA / 2.0f, 200, 22, TEXTO);
        desenhar_boneco(enfeites[0], CORES_CLIENTES[0], Tipo::CLIENTE);
        desenhar_boneco(enfeites[1], COR_COZINHEIRO, Tipo::COZINHEIRO);
        desenhar_boneco(enfeites[2], COR_GARCOM, Tipo::GARCOM);

        string linhas[] = {
            "Cada funcionário é uma THREAD; cada recurso disputado é um SEMÁFORO.",
            "Clientes chegam e fazem pedidos. Cozinheiros usam alimento + fogão e põem o prato no balcão.",
            "Garçons levam o prato até a mesa e recebem o pagamento.",
            "Balão amarelo sobre um boneco = aquela thread está bloqueada esperando um recurso.",
            "Entregue " + to_string(META_PRATOS) + " pratos para vencer. " + to_string(MAX_PERDIDOS) +
                " clientes perdidos e o restaurante fecha!",
        };
        for (int k = 0; k < 5; k++) texto_centro(linhas[k], LARGURA / 2.0f, 370 + k * 34.0f, 19, k == 3 ? AMBAR : TEXTO_FRACO);

        float a = 0.6f + 0.4f * sinf(t * 4);
        texto_centro("Pressione ENTER ou clique para começar", LARGURA / 2.0f, 590, 26, Fade(WHITE, a), true);
        texto_centro("Q para sair", LARGURA / 2.0f, 632, 16, TEXTO_FRACO);
        EndDrawing();
    }
    return false;
}

static void tela_final(bool venceu, const Foto& f, Cena& cena) {
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) break;
        BeginDrawing();
        ClearBackground(FUNDO);
        desenhar_cabecalho(f);
        cena.desenhar(f);
        DrawRectangle(0, 0, LARGURA, ALTURA, Fade(BLACK, 0.65f));
        texto_centro(venceu ? "VOCÊ VENCEU!" : "O RESTAURANTE FECHOU!", LARGURA / 2.0f, 250, 64,
                     venceu ? VERDE_OK : VERMELHO_X, true);
        texto_centro("Pratos entregues: " + to_string(f.entregues) + "     Dinheiro: R$ " + to_string(f.dinheiro) +
                         "     Clientes perdidos: " + to_string(f.perdidos),
                     LARGURA / 2.0f, 350, 24, TEXTO);
        texto_centro("Pressione ENTER para sair", LARGURA / 2.0f, 430, 22, TEXTO_FRACO);
        EndDrawing();
    }
}

// ============================================================
//  Thread principal
// ============================================================

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(LARGURA, ALTURA, "OverConcurrent");
    SetExitKey(KEY_ESCAPE);
    SetTargetFPS(60);
    carregar_fontes();

    if (!tela_titulo()) {
        CloseWindow();
        return 0;
    }

    // THREADS iniciais: o salao (clientes), 1 cozinheiro e 1 garcom.
    // A thread principal (esta) cuida da janela, do mouse e do teclado.
    vector<thread> threads;
    threads.emplace_back(cliente);
    threads.emplace_back(cozinheiro, 0);
    threads.emplace_back(garcom, 0);

    Cena cena;
    bool venceu = false, desistiu = false;
    Foto f;
    while (true) {
        if (WindowShouldClose()) { desistiu = true; break; }

        f = tirar_foto();
        if (f.entregues >= META_PRATOS) { venceu = true; break; }
        if (f.perdidos >= MAX_PERDIDOS) break;

        // teclado e mouse -> mesmas acoes da versao de terminal
        int tecla = 0;
        for (int c = GetCharPressed(); c != 0; c = GetCharPressed()) tecla = c;
        if (tecla == 'q' || tecla == 'Q') { desistiu = true; break; }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            auto botoes = botoes_da_loja(f);
            for (int k = 0; k < (int)botoes.size(); k++)
                if (CheckCollisionPointRec(GetMousePosition(), ret_botao(k))) tecla = botoes[k].tecla;
        }
        if (tecla) {
            processar_tecla(tecla, threads);
            f = tirar_foto();
        }

        cena.atualizar(f, GetFrameTime());

        BeginDrawing();
        ClearBackground(FUNDO);
        desenhar_cabecalho(f);
        cena.desenhar(f);
        DrawRectangle(0, (int)FIM_CENA, LARGURA, ALTURA - (int)FIM_CENA, FUNDO);
        desenhar_loja(f);
        desenhar_semaforos(f);
        desenhar_eventos(f);
        EndDrawing();
    }

    // Fim de jogo: avisa todas as threads e espera cada uma terminar
    aberto = false;
    for (auto& t : threads) t.join();

    if (!desistiu) tela_final(venceu, tirar_foto(), cena);
    CloseWindow();
    return 0;
}

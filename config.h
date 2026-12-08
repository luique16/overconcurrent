// config.h - Regras e balanceamento do OverConcurrent
// (mexa aqui para deixar o jogo mais facil ou mais dificil)
#pragma once

// ---------------- Objetivo ----------------
const int META_PRATOS  = 50;   // pratos entregues para vencer
const int MAX_PERDIDOS = 4;    // clientes perdidos para perder

// ---------------- Dinheiro ----------------
const int DINHEIRO_INICIAL = 30;
const int PRECO_PRATO      = 20;   // quanto cada prato entregue rende
const int CUSTO_LOTE       = 20;   // preco de um lote de alimento base
const int TAM_LOTE         = 5;    // unidades por lote

// ---------------- Recursos ----------------
const int ALIMENTO_INICIAL  = 5;   // estoque de alimento base no comeco
const int FOGOES_INICIAL    = 1;
const int MAX_FOGOES        = 3;
const int CAPACIDADE_BALCAO = 2;   // pratos prontos que cabem no balcao
const int MAX_FUNC          = 3;   // maximo de cozinheiros e de garcons

// ---------------- Precos das contratacoes ----------------
// Quanto mais gente voce ja tem, mais caro fica o proximo.
const int BASE_COZINHEIRO = 60;
const int BASE_GARCOM     = 40;
const int BASE_FOGAO      = 80;
const int CUSTO_COMPRADOR = 120;

inline int custo_cozinheiro(int atual) { return BASE_COZINHEIRO * atual; }
inline int custo_garcom(int atual)     { return BASE_GARCOM * atual; }
inline int custo_fogao(int atual)      { return BASE_FOGAO * atual; }

// ---------------- Tempos (em milissegundos) ----------------
const int PACIENCIA_MS      = 28000;   // cliente desiste depois disso
const int COZINHAR_MIN_MS   = 4000;
const int COZINHAR_MAX_MS   = 7000;
const int ENTREGAR_MIN_MS   = 3000;
const int ENTREGAR_MAX_MS   = 5000;
const int COMPRADOR_VIAGEM_MS = 3000;

// Os clientes chegam cada vez mais rapido a medida que voce entrega pratos.
const int CHEGADA_INICIAL_MS = 5000;
const int CHEGADA_MIN_MS     = 1500;
const int CHEGADA_RAMPA_MS   = 120;     // reducao por prato entregue

// O comprador automatico compra um lote quando o estoque chega nesse nivel.
const int LIMITE_ESTOQUE_COMPRADOR = 2;

# OverConcurrent — Manual do Jogo

**SSC0140 – Sistemas Operacionais I · ICMC/USP**
Trabalho: confecção de um jogo usando *threads* e semáforos

---

## Sumário

1. [Visão geral](#1-visão-geral)
2. [Instalação](#2-instalação)
3. [Como jogar](#3-como-jogar)
4. [Organização do código](#4-organização-do-código)
5. [Threads: por que e como foram usadas](#5-threads-por-que-e-como-foram-usadas)
6. [Semáforos: por que e como foram usados](#6-semáforos-por-que-e-como-foram-usados)
7. [Onde encontrar cada ponto no código-fonte](#7-onde-encontrar-cada-ponto-no-código-fonte)
8. [Ajustando a dificuldade](#8-ajustando-a-dificuldade)

---

## 1. Visão geral

OverConcurrent é um jogo de gerenciamento de restaurante que roda no terminal. O jogador é o dono da cozinha: contrata funcionários, compra fogões e repõe o estoque para atender os clientes antes que eles percam a paciência.

A ideia central do jogo é que **o restaurante funciona como um sistema operacional**:

- cada **funcionário é uma *thread*** que trabalha ao mesmo tempo que as outras;
- cada **recurso disputado** (pedidos, alimento, fogões, lugares no balcão) é controlado por um **semáforo**;
- quando um funcionário espera um recurso, a *thread* dele fica **bloqueada no semáforo**, e o jogador vê isso na tela ("esperando fogão livre", "esperando alimento base"…).

Assim, para jogar bem, o jogador precisa encontrar o **gargalo** do sistema, o mesmo raciocínio usado para analisar concorrência em SO.

---

## 2. Instalação

### Requisitos

| Item | Detalhe |
|---|---|
| Sistema | Linux (ou WSL no Windows). macOS também deve funcionar, desde que o compilador tenha suporte a `<semaphore>`. |
| Compilador | `g++` com suporte a **C++20** (GCC 11 ou mais novo) |
| Ferramentas | `make` |
| Terminal | Com suporte a UTF-8 e cores, com no mínimo **70 colunas × 28 linhas** |

### Bibliotecas

**Nenhuma biblioteca externa é necessária.** O jogo usa apenas:

- a **biblioteca padrão do C++**: `<thread>`, `<semaphore>`, `<atomic>`, `<chrono>`, `<queue>`, `<random>`;
- **chamadas POSIX** que já fazem parte do sistema: `termios.h` (ler tecla sem Enter), `poll.h` (esperar tecla com tempo limite) e `sys/ioctl.h` (tamanho do terminal).

A interface é desenhada com códigos de escape ANSI, então não é preciso instalar `ncurses` nem nada parecido.

No Ubuntu/Debian, se ainda não tiver o compilador:

```bash
sudo apt install build-essential
```

### Compilar e executar

```bash
make                # compila
./overconcurrent    # executa
make clean          # apaga os arquivos gerados na compilação (.o, .d e o executável)
```

> **Dica:** aumente a janela do terminal antes de começar. Se ela for menor que 70 × 28, a tela de abertura avisa.

---

## 3. Como jogar

### Objetivo

- **Vitória:** entregar **50 pratos**.
- **Derrota:** **4 clientes** desistirem de esperar e irem embora.

### Como o restaurante funciona

```
 Cliente ──pedido──▶ Cozinheiro ──prato──▶ Balcão ──▶ Garçom ──▶ Cliente paga R$ 20
                       ▲      ▲
               alimento base  fogão
              (estoque)     (limitado)
```

1. **Clientes chegam** e fazem pedidos, que entram numa fila. No começo chega um cliente a cada ~5 s. A cada prato entregue os clientes passam a chegar mais rápido, até um a cada ~1,5 s.
2. Um **cozinheiro** pega 1 unidade de **alimento base**, pega um **pedido**, reserva um lugar no **balcão** e espera um **fogão** livre. Ele cozinha por 4 a 7 s.
3. O prato vai para o **balcão**, que comporta no máximo **2 pratos**.
4. Um **garçom** pega o prato, leva até o cliente (3 a 5 s) e recebe **R$ 20**.
5. Um cliente que espera na fila por mais de **28 s** desiste e vai embora.

### Situação inicial

| Item | Valor inicial |
|---|---|
| Dinheiro | R$ 30 |
| Cozinheiros | 1 |
| Garçons | 1 |
| Fogões | 1 |
| Alimento base | 5 unidades |
| Comprador | não contratado |

### Teclas

| Tecla | Ação | Preço |
|---|---|---|
| `1` | Contratar cozinheiro (máx. 3) | R$ 60 × quantidade atual (R$ 60, depois R$ 120) |
| `2` | Contratar garçom (máx. 3) | R$ 40 × quantidade atual (R$ 40, depois R$ 80) |
| `3` | Comprar fogão (máx. 3) | R$ 80 × quantidade atual (R$ 80, depois R$ 160) |
| `4` | Contratar o comprador | R$ 120 |
| `5` | Comprar +5 de alimento base | R$ 20 |
| `Q` | Sair do jogo | — |

No menu, as opções em **verde** podem ser compradas agora e as em **cinza** não (falta dinheiro ou o limite já foi atingido).

O **comprador** é um funcionário que repõe o estoque sozinho: a cada meio segundo ele confere a despensa e, quando sobram 2 unidades ou menos (e há dinheiro), vai ao mercado (3 s) e compra um lote de 5.

### A tela

```
╔════════════════════════════════════════════════════════════════╗
║ OVERCONCURRENT     Meta ████░░░░░░░░░░░░░░░░ 12/50 pratos      ║  ← progresso
║ Dinheiro R$   70        Clientes perdidos ● ○ ○ ○ 1/4          ║  ← dinheiro e "vidas"
╠══ COZINHA ═════════════════════════════════════════════════════╣
║ Pedidos na fila   ███░░░░░░░░░ 3                               ║
║ Alimento base     ██░░░░░░░░░░ 4                               ║
║ Fogões            ■ □ ·  (1/2 em uso)                          ║  ← ■ ocupado □ livre · não comprado
║ Balcão de pratos  ██████░░░░░░ 1/2                             ║
╠══ EQUIPE ══════════════════════════════════════════════════════╣
║ Cozinheiro 1  ● cozinhando pedido #9                           ║  ← ● trabalhando
║ Cozinheiro 2  ○ esperando fogão livre                          ║  ← ○ bloqueado esperando algo
║ ...                                                            ║
╠══ CONTRATAR E COMPRAR ═════════════════════════════════════════╣
║ ...                                                            ║
╠══ ÚLTIMOS EVENTOS ═════════════════════════════════════════════╣
║ Garçom 1 entregou um prato  +R$ 20                             ║
╚════════════════════════════════════════════════════════════════╝
```

- **Cabeçalho:** progresso da meta, dinheiro em caixa e clientes perdidos.
- **Cozinha:** fila de pedidos, estoque de alimento, fogões e balcão.
- **Equipe:** o que cada funcionário (cada *thread*) está fazendo. **●** verde = trabalhando; **○** amarelo = bloqueado esperando um recurso.
- **Últimos eventos:** as quatro coisas mais recentes que aconteceram.

### Dicas

- **Leia os status "esperando…"**, porque eles mostram o gargalo:
  - cozinheiros "esperando fogão livre" → compre um **fogão**;
  - cozinheiros "esperando vaga no balcão" → contrate um **garçom**;
  - cozinheiros "esperando alimento base" → compre **alimento** (ou contrate o comprador);
  - cozinheiros "esperando pedido" → sua cozinha está folgada, guarde dinheiro.
- Contratar cozinheiros sem ter fogões suficientes só cria fila no fogão.
- O comprador libera suas mãos, mas é caro no começo do jogo.

---

## 4. Organização do código

| Arquivo | Conteúdo |
|---|---|
| `config.h` | Regras, preços e tempos do jogo (balanceamento) |
| `estado.h` / `estado.cpp` | **Os 6 semáforos**, o estado compartilhado e funções auxiliares |
| `cliente.cpp` | *Thread* do salão: gera pedidos e descarta clientes impacientes |
| `cozinheiro.cpp` | *Thread* do cozinheiro |
| `garcom.cpp` | *Thread* do garçom |
| `comprador.cpp` | *Thread* do comprador |
| `funcionarios.h` | Declaração das funções de cada *thread* |
| `acoes.h` / `acoes.cpp` | O que acontece quando o jogador aperta uma tecla (contratar = criar *thread*) |
| `main.cpp` | *Thread* principal: tela, teclado e fim de jogo |
| `tela.h` / `tela.cpp` | Desenho da interface (moldura, barras, cores) |
| `terminal.h` / `terminal.cpp` | Teclado sem Enter, tamanho do terminal e cores ANSI |
| `Makefile` | Compilação |

No código-fonte, cada ponto de uso de semáforo está marcado com um comentário **`[SEMAFORO n]`**, com o mesmo número usado na seção 6 deste manual.

---

## 5. Threads: por que e como foram usadas

### Por que usar threads

Num restaurante de verdade, várias pessoas trabalham **ao mesmo tempo**: enquanto um cozinheiro cozinha, outro espera o fogão, um garçom entrega um prato e um cliente novo chega. Modelar cada funcionário como uma *thread* faz o jogo se comportar exatamente assim:

- o trabalho acontece **em paralelo** de verdade, e não num laço que simula um de cada vez;
- a **disputa por recursos aparece naturalmente**: se há 3 cozinheiros e 1 fogão, duas *threads* ficam bloqueadas;
- **contratar alguém = criar uma *thread* nova**, o que deixa o efeito da decisão do jogador visível e concreto.

### Quais threads existem

| *Thread* | Quantidade | Arquivo | Função |
|---|---|---|---|
| Principal | 1 | `main.cpp` | Desenha a tela, lê o teclado, cria *threads* novas e encerra o jogo |
| Salão (clientes) | 1 | `cliente.cpp` | Gera pedidos e remove da fila os clientes impacientes |
| Cozinheiro | 1 a 3 | `cozinheiro.cpp` | Transforma alimento base em prato |
| Garçom | 1 a 3 | `garcom.cpp` | Leva os pratos do balcão ao cliente e recebe o pagamento |
| Comprador | 0 ou 1 | `comprador.cpp` | Repõe o estoque de alimento automaticamente |

Ao todo, o jogo roda com **de 4 a 9 *threads*** simultâneas.

### O que cada thread faz

**Salão (`cliente`)**: fica em laço até o jogo acabar:
1. espera o intervalo até o próximo cliente (e, enquanto espera, remove da fila quem passou de 28 s);
2. coloca o pedido novo na fila (com o mutex);
3. faz `pedidos.release()` para avisar os cozinheiros.

**Cozinheiro (`cozinheiro`)**: em laço:
1. `alimento.acquire()`: pega 1 alimento base (dorme se o estoque estiver vazio);
2. `pedidos.acquire()`: pega um pedido (dorme se a fila estiver vazia);
3. `vagas_balcao.acquire()`: reserva lugar no balcão (dorme se o balcão estiver cheio);
4. `fogoes.acquire()`: pega um fogão (dorme se todos estiverem ocupados);
5. cozinha de 4 a 7 s;
6. `fogoes.release()`: devolve o fogão;
7. `pratos_prontos.release()`: põe o prato no balcão e avisa os garçons.

**Garçom (`garcom`)**: em laço:
1. `pratos_prontos.acquire()`: espera um prato no balcão;
2. `vagas_balcao.release()`: pegou o prato, então libera o lugar no balcão;
3. leva o prato ao cliente (3 a 5 s);
4. soma R$ 20 ao caixa e +1 entregue (com o mutex).

**Comprador (`comprador`)**: em laço: a cada 0,5 s confere o estoque (com o mutex); se estiver baixo, "vai ao mercado" (3 s) e faz `alimento.release(5)`.

**Principal (`main`)**: em laço, a cada ~100 ms: tira uma cópia do estado, desenha a tela, verifica vitória ou derrota e trata a tecla apertada.

### Criação das threads

As 3 *threads* iniciais são criadas no `main.cpp`:

```cpp
vector<thread> threads;
threads.emplace_back(cliente);
threads.emplace_back(cozinheiro, 0);
threads.emplace_back(garcom, 0);
```

As demais nascem **durante o jogo**, quando o jogador contrata alguém (`acoes.cpp`):

```cpp
threads.emplace_back(cozinheiro, id);       // nasce uma THREAD nova
```

Cada cozinheiro e garçom recebe um `id` (0, 1 ou 2), que indica qual linha de status da tela ele atualiza.

### Encerramento das threads

Quando o jogo termina (vitória, derrota ou `Q`), a *thread* principal avisa todas as outras e espera cada uma terminar:

```cpp
aberto = false;                       // std::atomic<bool>
for (auto& t : threads) t.join();
```

Um problema importante resolvido aqui: uma *thread* bloqueada num `acquire()` comum **nunca acordaria** no fim do jogo (por exemplo, um cozinheiro esperando um pedido que não vai mais chegar), e o `join()` travaria o programa. Por isso as esperas usam a função `esperar()` (`estado.cpp`):

```cpp
bool esperar(counting_semaphore<>& s) {
    while (aberto) {
        if (s.try_acquire_for(chrono::milliseconds(200))) return true;
    }
    return false;
}
```

A *thread* continua **bloqueada (dormindo, sem gastar CPU)** dentro do semáforo, mas a cada 200 ms confere se o jogo acabou. Da mesma forma, `dormir()` dorme em fatias de 100 ms. Assim, toda *thread* percebe o fim do jogo e termina sozinha.

### Outros cuidados

- **Só a *thread* principal escreve na tela.** As outras apenas alteram o estado e registram eventos. Assim as mensagens nunca se misturam no terminal.
- A tela é desenhada a partir de uma **cópia do estado** (`tirar_foto()`), feita rapidamente com o mutex fechado. O desenho em si acontece sem segurar o mutex, então as outras *threads* não ficam esperando a tela.
- Cada *thread* tem seu **próprio gerador de números aleatórios** (`thread_local`), então não há disputa por ele.
- A variável `aberto` é `std::atomic<bool>`, pois é lida por todas as *threads* sem o mutex.

---

## 6. Semáforos: por que e como foram usados

Foram usados os semáforos da biblioteca padrão do C++20: `std::counting_semaphore` (semáforo de contagem) e `std::binary_semaphore` (semáforo binário). As operações são:

- **`acquire()`** (o *P* / *wait* / *down* visto em aula): decrementa o contador; se ele for 0, a *thread* **bloqueia** até alguém liberar;
- **`release()`** (o *V* / *signal* / *up*): incrementa o contador e acorda uma *thread* bloqueada, se houver.

Todos estão declarados e explicados em `estado.h` e definidos em `estado.cpp`.

### Resumo

| Nº | Semáforo | Tipo (valor inicial) | Quem faz `release` | Quem faz `acquire` | Representa |
|---|---|---|---|---|---|
| 1 | `pedidos` | contagem (0) | Salão | Cozinheiro | Pedidos esperando na fila |
| 2 | `alimento` | contagem (5) | Comprador / tecla `5` | Cozinheiro | Unidades de alimento base no estoque |
| 3 | `fogoes` | contagem (1) | Cozinheiro (devolve) / tecla `3` | Cozinheiro | Fogões livres |
| 4 | `vagas_balcao` | contagem (2) | Garçom | Cozinheiro | Lugares **livres** no balcão |
| 5 | `pratos_prontos` | contagem (0) | Cozinheiro | Garçom | Pratos **prontos** no balcão |
| 6 | `mutex_estado` | binário (1) | Todas | Todas | Exclusão mútua do estado compartilhado |

### Padrões clássicos implementados

- **Produtor-consumidor**: `pedidos` (salão → cozinheiro).
- **Produtor-consumidor com buffer limitado**: `vagas_balcao` + `pratos_prontos` (cozinheiro → garçom).
- **Controle de recursos limitados**: `alimento` e `fogoes`.
- **Exclusão mútua**: `mutex_estado`.

### Semáforo 1: `pedidos` (produtor-consumidor)

**Por quê:** o cozinheiro não deve ficar consultando a fila em laço ("tem pedido? tem pedido?"), o que desperdiçaria CPU. Ele deve **dormir** até existir um pedido.

**Como:** o semáforo começa em 0. O salão (produtor) coloca o pedido na fila e faz `release()`. O cozinheiro (consumidor) faz `acquire()` e só passa quando há pedido. **Cada pedido na fila corresponde a exatamente uma permissão no semáforo.**

```cpp
// cliente.cpp
{ Trava t; fila_pedidos.push({id, steady_clock::now()}); }
pedidos.release();      // [SEMAFORO 1] avisa: tem pedido novo

// cozinheiro.cpp
if (!esperar(pedidos)) break;               // [SEMAFORO 1] acquire
{ Trava t; pedido = fila_pedidos.front(); fila_pedidos.pop(); }
```

**Detalhe importante: o cliente impaciente.** Quando um cliente desiste, o pedido dele sai da fila sem ser cozinhado. Para manter "1 pedido = 1 permissão", a *thread* do salão também precisa **consumir a permissão** correspondente. Isso é feito com `try_acquire()` (que não bloqueia), dentro do mutex (`descartar_vencidos()` em `cliente.cpp`):

```cpp
if (!pedidos.try_acquire()) return;   // um cozinheiro está pegando esse pedido agora
fila_pedidos.pop();
perdidos++;
```

Se o `try_acquire()` falhar, é porque um cozinheiro acabou de pegar a permissão e vai retirar esse pedido da fila; então o salão não faz nada. Assim **a fila e o semáforo nunca ficam fora de sincronia**: nenhum cozinheiro acorda e encontra a fila vazia.

### Semáforo 2: `alimento` (recurso limitado)

**Por quê:** cada prato gasta 1 unidade de alimento base. Sem estoque, ninguém cozinha, e os cozinheiros devem esperar sem gastar CPU.

**Como:** o valor do semáforo **é** o estoque. O cozinheiro faz `acquire()` (gasta 1). O comprador e a tecla `5` fazem `release(5)` (repõem um lote), o que acorda na hora os cozinheiros que estavam esperando.

```cpp
// cozinheiro.cpp
if (!esperar(alimento)) break;          // [SEMAFORO 2] acquire

// estado.cpp — comprar_lote(), usado pela tecla 5 e pelo comprador
alimento.release(TAM_LOTE);             // repõe o estoque
```

### Semáforo 3: `fogoes` (recurso limitado e que cresce)

**Por quê:** só é possível cozinhar com um fogão livre, e existem poucos. É o exemplo clássico de um conjunto de N recursos idênticos.

**Como:** o semáforo começa com o número de fogões (1). O cozinheiro faz `acquire()` antes de cozinhar e `release()` depois. Quando o jogador **compra um fogão**, o jogo simplesmente faz mais um `release()`: o semáforo ganha uma permissão a mais, e um cozinheiro que estava bloqueado acorda imediatamente.

```cpp
// cozinheiro.cpp
if (!esperar(fogoes)) break;            // [SEMAFORO 3] acquire
dormir(sortear(COZINHAR_MIN_MS, COZINHAR_MAX_MS));   // cozinha
fogoes.release();                       // [SEMAFORO 3] devolve o fogão

// acoes.cpp — comprar fogão
fogoes.release();                       // [SEMAFORO 3] +1 fogão
```

### Semáforos 4 e 5: `vagas_balcao` e `pratos_prontos` (buffer limitado)

**Por quê:** o balcão é um **buffer de tamanho limitado** (2 pratos) entre produtores (cozinheiros) e consumidores (garçons). Precisamos de duas garantias:
- o cozinheiro não pode colocar prato com o balcão **cheio**;
- o garçom não pode pegar prato com o balcão **vazio**.

**Como:** é a solução clássica com **dois semáforos de contagem**:
- `vagas_balcao` conta os lugares **livres** (começa em 2);
- `pratos_prontos` conta os pratos **prontos** (começa em 0).

```cpp
// cozinheiro.cpp (produtor)
if (!esperar(vagas_balcao)) break;      // [SEMAFORO 4] reserva um lugar
...                                     // pega fogão e cozinha
pratos_prontos.release();               // [SEMAFORO 5] avisa: prato no balcão

// garcom.cpp (consumidor)
if (!esperar(pratos_prontos)) break;    // [SEMAFORO 5] espera um prato
vagas_balcao.release();                 // [SEMAFORO 4] libera o lugar
```

**Por que o cozinheiro reserva o balcão *antes* de pegar o fogão?** Se fosse o contrário, um cozinheiro poderia terminar de cozinhar, encontrar o balcão cheio e ficar **segurando o fogão parado** enquanto espera um garçom, impedindo outros cozinheiros de usar o fogão. Reservando o lugar antes, quem está no fogão sempre tem onde colocar o prato.

### Semáforo 6: `mutex_estado` (exclusão mútua)

**Por quê:** várias *threads* leem e alteram as mesmas variáveis: dinheiro, pratos entregues, clientes perdidos, a fila de pedidos, os status da tela e o registro de eventos. Sem proteção ocorrem **condições de corrida**. Por exemplo, dois garçons fazendo `dinheiro += 20` ao mesmo tempo podem ler o mesmo valor antigo, e um dos pagamentos se perde.

**Como:** um semáforo **binário** iniciado em 1 funciona como mutex. Para não esquecer de liberar, foi criada a struct `Trava` (`estado.h`), que faz `acquire()` no construtor e `release()` automaticamente ao sair do bloco `{ }`:

```cpp
struct Trava {
    Trava()  { mutex_estado.acquire(); }
    ~Trava() { mutex_estado.release(); }
};

// uso (garcom.cpp):
{ Trava t; dinheiro += PRECO_PRATO; entregues++; }
```

Regras seguidas no código:
- **toda** leitura ou escrita do estado compartilhado acontece com a `Trava` ativa;
- **nenhuma *thread* fica bloqueada em outro semáforo segurando o mutex**: os `acquire()` dos semáforos 1 a 5 são sempre feitos **fora** da `Trava`. Se não fosse assim, uma *thread* dormindo no fogão com o mutex fechado travaria o jogo inteiro;
- o semáforo binário **não é recursivo**: a mesma *thread* não pode fechar a `Trava` duas vezes seguidas, por isso as funções auxiliares (`registrar`, `mudar_status`, `comprar_lote`) fecham a própria `Trava` e nunca são chamadas com ela já fechada.

### Por que não existe deadlock

Um *deadlock* exige **espera circular**: A espera algo de B, que espera algo de A. O jogo evita isso assim:

1. **Ordem fixa:** todos os cozinheiros pegam os recursos sempre na mesma ordem: **alimento → pedido → vaga no balcão → fogão**.
2. **Quem libera não depende de quem espera:** os recursos que o cozinheiro espera são liberados pelo salão (pedidos), pelos garçons (vagas no balcão), pelo comprador ou jogador (alimento), ou por um cozinheiro que **já tem tudo** e só precisa terminar de cozinhar (fogão). Nenhum deles precisa de algo que o cozinheiro bloqueado está segurando.
3. **O mutex nunca é segurado durante uma espera** (veja o semáforo 6).

Logo, não há ciclo de espera, e o sistema sempre avança enquanto houver clientes, alimento e dinheiro.

---

## 7. Onde encontrar cada ponto no código-fonte

| O que | Onde |
|---|---|
| Declaração e explicação dos 6 semáforos | `estado.h` (comentários `[SEMAFORO 1]` a `[SEMAFORO 6]`) |
| Criação dos semáforos com o valor inicial | `estado.cpp` |
| `Trava` (mutex com liberação automática) | `estado.h` |
| `esperar()` e `dormir()` (espera que percebe o fim do jogo) | `estado.cpp` |
| Produtor do semáforo 1 e descarte de cliente impaciente | `cliente.cpp` |
| Ordem de aquisição dos recursos e explicação do *deadlock* | `cozinheiro.cpp` (comentário no topo) |
| Consumidor do buffer limitado | `garcom.cpp` |
| Reposição de estoque automática | `comprador.cpp` |
| Contratar = criar *thread*; comprar fogão = `release()` | `acoes.cpp` |
| Criação das *threads* iniciais, `aberto = false` e `join()` | `main.cpp` |

---

## 8. Ajustando a dificuldade

Todas as regras ficam em `config.h`: meta de pratos, número de clientes perdidos para perder, dinheiro e estoque iniciais, capacidade do balcão, preços, tempos de cozinhar e entregar, paciência do cliente e velocidade de chegada. Depois de alterar, basta rodar `make` de novo. Os arquivos que dependem de `config.h` são recompilados automaticamente.

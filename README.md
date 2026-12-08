# OverConcurrent – Manual do Jogo

OverConcurrent é um jogo de gerenciamento de cozinha para o terminal. Cada funcionário do restaurante é uma **thread** e tudo o que eles disputam (pedidos, alimento base, fogões, balcão) é controlado por **semáforos**.

---

## 1. Instalação

**Requisitos**

- Linux (ou WSL no Windows; macOS também deve funcionar se o compilador suportar `<semaphore>`)
- `g++` com suporte a C++20 (GCC 11 ou mais novo; testado com GCC 13.3) e `make`
- Terminal com UTF-8, de pelo menos **70 colunas × 28 linhas**

**Bibliotecas:** nenhuma externa. O jogo usa só a biblioteca padrão do C++ (`<thread>`, `<semaphore>`, etc.) e chamadas POSIX do próprio sistema (`termios`, `poll`). A interface é feita com códigos de escape ANSI, então não precisa instalar ncurses nem nada parecido.

**Compilar e executar**

```
make
./overconcurrent
```

`make clean` apaga os arquivos compilados.

---

## 2. Como jogar

**Objetivo:** entregar **50 pratos**. Se **4 clientes** desistirem de esperar, o restaurante fecha (game over).

**O que acontece no restaurante**

1. Clientes chegam e fazem pedidos. Quanto mais pratos você entrega, mais rápido eles chegam.
2. Um **cozinheiro** pega um pedido, gasta 1 unidade de **alimento base** e cozinha em um **fogão**. O prato vai para o **balcão** (cabem 2).
3. Um **garçom** pega o prato no balcão, leva ao cliente e recebe **R$ 20**.
4. Cliente que espera mais de 28 s vai embora.

Você começa com R$ 30, 1 cozinheiro, 1 garçom, 1 fogão e 5 unidades de alimento base.

**Teclas**

| Tecla | Ação | Preço |
|---|---|---|
| `1` | Contratar cozinheiro (máx. 3) | R$ 60 × quantidade atual |
| `2` | Contratar garçom (máx. 3) | R$ 40 × quantidade atual |
| `3` | Comprar fogão (máx. 3) | R$ 80 × quantidade atual |
| `4` | Contratar o comprador (repõe o estoque sozinho) | R$ 120 |
| `5` | Comprar +5 de alimento base | R$ 20 |
| `Q` | Sair | – |

Opções verdes podem ser compradas agora; as cinzas, não.

**A tela**

- **Cabeçalho:** progresso da meta, dinheiro e clientes perdidos.
- **Cozinha:** fila de pedidos, estoque de alimento base, fogões (■ ocupado, □ livre) e balcão.
- **Equipe:** o que cada funcionário está fazendo (● trabalhando, ○ esperando algo).
- **Últimos eventos:** o que aconteceu há pouco.

**Dicas**

- Fique de olho nos status "esperando…": eles mostram o gargalo. Se os cozinheiros esperam **fogão**, compre fogão. Se esperam **vaga no balcão**, contrate garçom. Se esperam **alimento base**, compre estoque.
- Contratar cozinheiros demais sem fogões suficientes só gera fila.
- O comprador automático libera suas mãos, mas custa caro no começo.

---

## 3. Estrutura do código

| Arquivo | Conteúdo |
|---|---|
| `config.h` | Regras, preços e tempos (balanceamento do jogo) |
| `estado.h` / `estado.cpp` | **Semáforos** e estado compartilhado |
| `cliente.cpp` | Thread do salão (gera pedidos) |
| `cozinheiro.cpp` | Thread do cozinheiro |
| `garcom.cpp` | Thread do garçom |
| `comprador.cpp` | Thread do comprador |
| `acoes.cpp` | Teclas do jogador (contratar e comprar) |
| `tela.cpp` | Interface (moldura, barras, cores) |
| `terminal.cpp` | Teclado sem Enter e cores ANSI |
| `main.cpp` | Thread principal: tela, teclado e fim de jogo |

Nos arquivos, os pontos de uso dos semáforos estão marcados com comentários `[SEMAFORO n]`.

---

## 4. Threads: onde, como e por quê

**Por quê.** O jogo simula um restaurante em que várias pessoas trabalham ao mesmo tempo. Com uma thread por funcionário, cozinhar e entregar acontecem em paralelo, e a disputa por fogão, alimento e balcão aparece naturalmente. O desempenho do jogador depende de como ele equilibra essa equipe.

**Quais threads existem**

| Thread | Quantidade | Arquivo | Função |
|---|---|---|---|
| Principal | 1 | `main.cpp` | Desenha a tela, lê o teclado, cria threads novas e encerra o jogo |
| Cliente (salão) | 1 | `cliente.cpp` | Gera pedidos e descarta os de clientes impacientes |
| Cozinheiro | 1 a 3 | `cozinheiro.cpp` | Transforma alimento base em prato |
| Garçom | 1 a 3 | `garcom.cpp` | Leva pratos do balcão ao cliente |
| Comprador | 0 ou 1 | `comprador.cpp` | Repõe o estoque automaticamente |

**Como**

- **Criação:** `main.cpp` cria as 3 threads iniciais com `threads.emplace_back(...)`. Cada contratação do jogador (`acoes.cpp`) cria uma thread nova na hora.
- **Encerramento:** ao fim do jogo, a principal faz `aberto = false` e chama `join()` em todas. `aberto` é um `std::atomic<bool>`.
- **Nenhuma thread fica presa para sempre.** As esperas usam `try_acquire_for` com 200 ms (função `esperar()` em `estado.cpp`) e as pausas usam `dormir()`, que dorme em fatias de 100 ms. As duas conferem `aberto`, então toda thread percebe o fim do jogo e termina.
- **Só a thread principal escreve na tela.** As demais apenas atualizam o estado e registram eventos. Assim as mensagens não se misturam.
- Cada thread tem seu **próprio gerador de números aleatórios** (`thread_local`), sem compartilhamento.

---

## 5. Semáforos: onde, como e por quê

| Semáforo | Tipo (valor inicial) | Quem faz `release` | Quem faz `acquire` | Para quê |
|---|---|---|---|---|
| `pedidos` | contagem (0) | Cliente | Cozinheiro | Cozinheiro dorme enquanto não há pedido (produtor-consumidor) |
| `alimento` | contagem (5) | Comprador / tecla `5` | Cozinheiro | Estoque: sem alimento base, ninguém cozinha |
| `fogoes` | contagem (1) | Cozinheiro (devolve) / tecla `3` (fogão novo) | Cozinheiro | Recurso limitado: só cozinha quem pega um fogão livre |
| `vagas_balcao` | contagem (2) | Garçom | Cozinheiro | Lugares **livres** no balcão: com o balcão cheio, o cozinheiro espera |
| `pratos_prontos` | contagem (0) | Cozinheiro | Garçom | Pratos **prontos** no balcão: sem prato, o garçom espera |
| `mutex_estado` | binário (1) | todas as threads | todas as threads | Exclusão mútua: protege dinheiro, contadores, filas, status e log |

**Padrões clássicos usados**

- **Produtor-consumidor** com fila (`pedidos`: cliente → cozinheiro).
- **Produtor-consumidor com buffer limitado** (`vagas_balcao` + `pratos_prontos`: cozinheiro → garçom).
- **Recursos limitados** (`alimento` e `fogoes`).
- **Exclusão mútua** (`mutex_estado`).

**Exclusão mútua.** Todas as variáveis compartilhadas (dinheiro, contadores, fila de pedidos, status) só são lidas ou alteradas com `mutex_estado` fechado. Para facilitar, a struct `Trava` (`estado.h`) faz `acquire` no construtor e `release` ao sair do bloco `{ }`:

```cpp
{ Trava t; dinheiro += PRECO_PRATO; entregues++; }
```

Sem isso, duas threads somando dinheiro ao mesmo tempo poderiam perder uma atualização.

**Sem deadlock.** O cozinheiro sempre pega os recursos na mesma ordem: **alimento → pedido → vaga no balcão → fogão**. Cada recurso que ele espera é liberado por quem não depende dele (cliente, garçom, comprador) ou por um cozinheiro que já tem tudo e só precisa terminar de cozinhar. Por isso não existe espera circular.

**Dois detalhes de sincronização**

1. **Comprar um fogão** é `fogoes.release()`: aumenta o número de permissões do semáforo, e um cozinheiro bloqueado acorda na hora (`acoes.cpp`).
2. **Cliente impaciente** (`descartar_vencidos` em `cliente.cpp`): cada pedido na fila tem uma permissão em `pedidos`. Para remover um pedido sem cozinhar, a thread também faz `pedidos.try_acquire()`. Se falhar, um cozinheiro já está pegando aquele pedido, e ela deixa para lá. Assim a fila e o semáforo nunca ficam fora de sincronia.

---

## 6. Testes realizados

- Compilação com `-Wall -Wextra` sem avisos.
- Partidas completas (cerca de 3 minutos cada) automatizadas em um pseudo-terminal: vitória com jogadores que contratam e compram (perdendo de 0 a 2 clientes), derrota com jogador que não faz nada.
- Execução com **ThreadSanitizer** (`-fsanitize=thread`) em partidas completas, **sem nenhum aviso** de condição de corrida.
- Saída com `Q` e com `Ctrl+C` restaura o terminal.

## 7. Ajustando a dificuldade

Abra `config.h`: meta de pratos, preços, tempos de cozinhar e entregar, paciência do cliente e velocidade de chegada estão todos lá.

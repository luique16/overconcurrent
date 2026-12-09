# Versão com interface gráfica (proposta para o grupo decidir)

Esta pasta tem **duas versões** do OverConcurrent, que usam **as mesmas threads e os mesmos semáforos**:

| Versão | Compilar | Executar |
|---|---|---|
| Terminal (a original) | `make` | `./overconcurrent` |
| Interface gráfica (nova) | `make gui` | `./overconcurrent_gui` |

## Origem: feita com IA

A interface gráfica (`gui.cpp`) e as mudanças no núcleo listadas abaixo foram **escritas com ajuda de IA (Claude, da Anthropic)**. Se o grupo decidir usar esta versão, avaliem se precisam declarar isso na entrega, de acordo com o que a professora permite. Também é importante que todos entendam o que mudou no núcleo, porque isso pode ser perguntado na apresentação.

## O que a interface mostra

- **Salão:** os clientes entram, fazem fila (cada um com uma barra de paciência), sentam numa mesa quando um cozinheiro pega o pedido e vão embora felizes quando o prato chega. Quem desiste sai bravo.
- **Cozinha:** cada cozinheiro anda até o recurso que está esperando (despensa, quadro de pedidos, balcão ou fila do fogão) e fica parado lá com um **balão amarelo**. O balão amarelo significa que aquela thread está bloqueada no semáforo.
- **Balcão:** mostra os pratos prontos e as vagas **reservadas** por quem está no fogão.
- **Loja:** dá para comprar clicando ou usando as teclas 1 a 5, como no terminal. O que se compra aparece na cena.
- **Painel "Semáforos (ao vivo)":** mostra o valor de cada um dos 6 semáforos e quantas threads estão bloqueadas em cada um.

## O que mudou em relação ao código original

A lógica dos semáforos e a ordem das operações **não mudaram**. As mudanças servem para a interface saber onde desenhar cada boneco:

| Arquivo | Mudança |
|---|---|
| `estado.h` | Novo `enum class Etapa`; campos `etapa` e `pedido` em `Status`; `queue<int> balcao` no lugar de `int qtd_balcao`; a `Foto` agora inclui a fila de clientes |
| `estado.cpp` | `mudar_status` recebe a etapa; `tirar_foto` copia a fila de clientes |
| `cozinheiro.cpp` | Informa a etapa; guarda o número do pedido que tem em mãos; coloca o número do pedido no balcão |
| `garcom.cpp` | Informa a etapa; retira do balcão o número do pedido; o evento diz "entregou o pedido #N" |
| `comprador.cpp` | Informa a etapa |
| `Makefile` | Alvo novo `make gui` |
| **Novos** | `gui.cpp`, `raylib/` (biblioteca), `assets/` (fonte com acentos) |

**Por que o balcão passou a guardar o número do pedido:** antes os pratos no balcão eram anônimos, e a interface não tinha como saber para qual cliente ia cada prato. Agora o balcão é um buffer limitado com itens de verdade (como a fila de pedidos). Os semáforos `vagas_balcao` e `pratos_prontos` continuam fazendo exatamente o mesmo papel.

## Bibliotecas

- **raylib 5.5** já vem compilada na pasta `raylib/` (versão oficial para Linux x86-64, baixada de https://github.com/raysan5/raylib/releases/tag/5.5, licença zlib em `raylib/LICENSE`). Não precisa instalar.
- **Fonte DejaVu Sans** em `assets/` (licença em `assets/DEJAVU_LICENSE`), usada porque a fonte padrão da raylib não tem acentos.
- O sistema precisa ter **interface gráfica (X11) e OpenGL**, o que qualquer Linux com desktop já tem.

**Limitações:** a raylib incluída funciona só em **Linux x86-64**. Em macOS, em computadores ARM ou no WSL sem suporte gráfico (WSLg), a versão gráfica não compila como está. A versão de terminal funciona normalmente nesses casos.

## Manual

O `README.md` desta pasta é o original e tem alguns valores desatualizados em relação ao `config.h`. O manual corrigido (`MANUAL.md` e `manual.tex`, para o Overleaf) está na raiz do zip. Ele descreve a **versão de terminal**. Se o grupo adotar a interface, falta acrescentar uma seção sobre ela.

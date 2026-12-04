# Integrante 2: Substituição de Blocos (FIFO e LRU) e Swap

## O que foi entregue

| Arquivo | Conteúdo |
|---|---|
| `src/memory/replacement.hpp/.cpp` | `GerenciadorSubstituicao`: FIFO, LRU, área de swap, dirty bit, penalidade de disco e estatísticas |
| `src/memory.hpp/.cpp` | Dois ganchos novos na MMU (`definirGanchosSubstituicao`): carga de bloco e liberação de processo. Nada do que já existia mudou de comportamento |
| `tests/teste_substituicao.cpp` | 8 testes, entre eles as cadeias clássicas (Silberschatz: FIFO 15 / LRU 12; anomalia de Belady) |
| `tests/experimento_substituicao.cpp` | Gera `log/substituicao.csv` (FIFO x LRU de 2 a 64 quadros) para o artigo |
| `docs/artigo/secao_substituicao.tex` | Subseção do artigo IEEE com pseudocódigo, fluxograma (TikZ), tabelas, gráfico e discussão |
| `Makefile` | `make test_substituicao`, `make experimento_substituicao` e o módulo novo dentro do `make test` |

## Como usar (Integrantes 3, 4 e 5)

```cpp
#include "src/memory/replacement.hpp"

// No início da simulação, ANTES de carregar os jobs com o RAMLoader:
GerenciadorSubstituicao::configurar(PoliticaSubstituicao::LRU, 16); // 16 quadros de usuário

// ... carregar o lote e executar ...

EstatisticasSubstituicao e = GerenciadorSubstituicao::obterEstatisticas();
// e.pageFaults, e.pageHits, e.taxaPageFault, e.substituicoes,
// e.swapOuts, e.swapIns, e.acessosDisco, e.ciclosPenalidade

GerenciadorSubstituicao::imprimirEstatisticas(arquivoLog); // ou std::cout
```

Cada swap-in/out já entra na mesma contabilidade de disco do baseline:
`ClockCore::tickDisco(1)`, `acessosDisco` e `MetricsTracker::registrarAcessoDisco()`.

`configurar()` já chama `MMU::inicializar()`. Não chame `MMU::inicializar()` depois dele,
porque isso apaga as tabelas e deixa o swap desatualizado.

Para ler a política pela linha de comando (Integrante 4, `main.cpp`):

```cpp
PoliticaSubstituicao pol;
if (GerenciadorSubstituicao::interpretarPolitica("lru", pol)) { /* ok */ }
```

## Pontos de atenção para a integração

1. **Integrante 3 (Unidade de Controle):** hoje `control_unit.cpp` acessa a RAM com
   `LerMemoria(endereco + 512)`, ou seja, por endereço **físico**. A substituição só
   funciona de verdade quando `fetch`, `LOAD`, `STORE` passarem a usar
   `MMU::lerMemoriaProcesso(pid, enderecoLogico)` / `MMU::escreverMemoriaProcesso(...)`,
   com o PC e os desvios (BEQ/JUMP) em endereço **lógico** (começando em 0, sem somar 512).
2. **Penalidade por núcleo:** cada swap-in/out já soma 50 ciclos no `ClockCore`.
   Para atribuir a espera ao núcleo que causou a falta, leia `obterEstatisticas().ciclosPenalidade`
   antes e depois do `step()` daquele núcleo e some a diferença ao tempo dele.
3. **Fim de processo:** chamar `MMU::desalocarProcesso(pid)` já descarta os blocos do processo
   que estavam no swap (gancho automático).
4. **Integrante 5 (workload):** `LOAD`/`STORE` usam endereço de 8 bits (blocos lógicos 0 a 3) e
   `JUMP` usa 12 bits (até o bloco 63). Para estressar a memória, use jobs com variáveis
   espalhadas nos endereços `0x40`, `0x80` e `0xC0` (um bloco diferente cada) e configure
   poucos quadros (ex.: 4 a 8) com vários processos ao mesmo tempo.

## Decisões de projeto

- **Substituição global:** qualquer bloco de usuário residente pode ser vítima.
- **FIFO** usa um contador sequencial de carga (não o clock), porque vários blocos são
  carregados no mesmo ciclo em t = 0.
- **LRU** usa o `ultimoAcesso` (clockGlobal) que a MMU grava a cada tradução; empate pela ordem de carga.
- **Dirty bit:** o bloco vítima só é gravado no disco se foi modificado ou se ainda não tem cópia lá.
- A substituição foi validada contra um simulador independente em Python, com os mesmos resultados
  para todos os tamanhos de memória do experimento.
